#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <arm_sve.h>

// Nibble-lookup validation and offset tables (same algorithm as the SSSE3 and
// AVX2 decoders). Each table has 16 entries, so every lookup fits inside the
// low 16 bytes of a single vector register at any SVE vector length.
static const uint8_t sve2_dec_lut_lo[16] = {
	0x15U, 0x11U, 0x11U, 0x11U, 0x11U, 0x11U, 0x11U, 0x11U,
	0x11U, 0x11U, 0x13U, 0x1AU, 0x1BU, 0x1BU, 0x1BU, 0x1AU,
};

static const uint8_t sve2_dec_lut_hi[16] = {
	0x10U, 0x10U, 0x01U, 0x02U, 0x04U, 0x08U, 0x04U, 0x08U,
	0x10U, 0x10U, 0x10U, 0x10U, 0x10U, 0x10U, 0x10U, 0x10U,
};

// Offsets modulo 256: +16 ('/'), +19 ('+'), +4 ('0'..'9'), -65 ('A'..'Z'),
// -71 ('a'..'z').
static const uint8_t sve2_dec_lut_roll[16] = {
	  0U,  16U,  19U,   4U, 191U, 191U, 185U, 185U,
	  0U,   0U,   0U,   0U,   0U,   0U,   0U,   0U,
};

static BASE64_FORCE_INLINE bool
dec_loop_sve2_inner (struct base64_params *p,
                     const svuint8_t       lut_lo,
                     const svuint8_t       lut_hi,
                     const svuint8_t       lut_roll)
{
	const svbool_t pg = svptrue_b8();

	// Load 4 * VL bytes and deinterleave into quad lanes.
	const svuint8x4_t str = svld4_u8(pg, p->src.buf);
	svuint8_t s0 = svget4_u8(str, 0);
	svuint8_t s1 = svget4_u8(str, 1);
	svuint8_t s2 = svget4_u8(str, 2);
	svuint8_t s3 = svget4_u8(str, 3);

	// Split each byte into high and low nibbles (both strictly in 0..15).
	const svuint8_t h0 = svlsr_n_u8_x(pg, s0, 4);
	const svuint8_t h1 = svlsr_n_u8_x(pg, s1, 4);
	const svuint8_t h2 = svlsr_n_u8_x(pg, s2, 4);
	const svuint8_t h3 = svlsr_n_u8_x(pg, s3, 4);

	const svuint8_t l0 = svand_n_u8_x(pg, s0, 0x0FU);
	const svuint8_t l1 = svand_n_u8_x(pg, s1, 0x0FU);
	const svuint8_t l2 = svand_n_u8_x(pg, s2, 0x0FU);
	const svuint8_t l3 = svand_n_u8_x(pg, s3, 0x0FU);

	// Classify each character; any non-zero bit means invalid input or '='.
	const svuint8_t e0 = svand_u8_x(pg, svtbl_u8(lut_lo, l0), svtbl_u8(lut_hi, h0));
	const svuint8_t e1 = svand_u8_x(pg, svtbl_u8(lut_lo, l1), svtbl_u8(lut_hi, h1));
	const svuint8_t e2 = svand_u8_x(pg, svtbl_u8(lut_lo, l2), svtbl_u8(lut_hi, h2));
	const svuint8_t e3 = svand_u8_x(pg, svtbl_u8(lut_lo, l3), svtbl_u8(lut_hi, h3));

	const svuint8_t err = svorr_u8_x(pg, svorr_u8_x(pg, e0, e1), svorr_u8_x(pg, e2, e3));
	if (svptest_any(pg, svcmpne_n_u8(pg, err, 0U))) {
		return false;
	}

	// Translate ASCII characters to 6-bit values; '/' (0x2F) uses index 1.
	s0 = svadd_u8_x(pg, s0, svtbl_u8(lut_roll, svsub_n_u8_m(svcmpeq_n_u8(pg, s0, 0x2FU), h0, 1U)));
	s1 = svadd_u8_x(pg, s1, svtbl_u8(lut_roll, svsub_n_u8_m(svcmpeq_n_u8(pg, s1, 0x2FU), h1, 1U)));
	s2 = svadd_u8_x(pg, s2, svtbl_u8(lut_roll, svsub_n_u8_m(svcmpeq_n_u8(pg, s2, 0x2FU), h2, 1U)));
	s3 = svadd_u8_x(pg, s3, svtbl_u8(lut_roll, svsub_n_u8_m(svcmpeq_n_u8(pg, s3, 0x2FU), h3, 1U)));

	// Pack four 6-bit values into three output bytes.
	const svuint8_t d0 = svsli_n_u8(svlsr_n_u8_x(pg, s1, 4), s0, 2);
	const svuint8_t d1 = svsli_n_u8(svlsr_n_u8_x(pg, s2, 2), s1, 4);
	const svuint8_t d2 = svsli_n_u8(s3,                      s2, 6);

	// Interleave and store 3 * VL decoded bytes.
	svst3_u8(pg, p->dst.buf, svcreate3_u8(d0, d1, d2));

	p->src.buf += svcntb() * 4;
	p->dst.buf += svcntb() * 3;

	return true;
}

static BASE64_FORCE_INLINE void
dec_loop_sve2 (struct base64_params *p)
{
	const size_t step_in = svcntb() * 4;

	if (p->src.len < step_in) {
		return;
	}

	const size_t rounds = p->src.len / step_in;
	const svbool_t p16 = svwhilelt_b8_u64(0, 16);

	const svuint8_t lut_lo   = svld1_u8(p16, sve2_dec_lut_lo);
	const svuint8_t lut_hi   = svld1_u8(p16, sve2_dec_lut_hi);
	const svuint8_t lut_roll = svld1_u8(p16, sve2_dec_lut_roll);

	for (size_t i = rounds / 4; i > 0; i--) {
		if (!dec_loop_sve2_inner(p, lut_lo, lut_hi, lut_roll) ||
		    !dec_loop_sve2_inner(p, lut_lo, lut_hi, lut_roll) ||
		    !dec_loop_sve2_inner(p, lut_lo, lut_hi, lut_roll) ||
		    !dec_loop_sve2_inner(p, lut_lo, lut_hi, lut_roll)) {
			return;
		}
	}

	if ((rounds & 3) >= 2) {
		if (!dec_loop_sve2_inner(p, lut_lo, lut_hi, lut_roll) ||
		    !dec_loop_sve2_inner(p, lut_lo, lut_hi, lut_roll)) {
			return;
		}
	}

	if (rounds & 1) {
		dec_loop_sve2_inner(p, lut_lo, lut_hi, lut_roll);
	}
}
