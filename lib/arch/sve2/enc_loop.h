#pragma once

#include <stddef.h>
#include <stdint.h>
#include <arm_sve.h>

static BASE64_FORCE_INLINE svuint8x4_t
enc_reshuffle_sve2 (const svbool_t    pg,
                    const svuint8x3_t in)
{
	const svuint8_t i0 = svget3_u8(in, 0);
	const svuint8_t i1 = svget3_u8(in, 1);
	const svuint8_t i2 = svget3_u8(in, 2);

	const svuint8_t o0 = svlsr_n_u8_x(pg, i0, 2);
	const svuint8_t o1 = svand_n_u8_x(pg, svsli_n_u8(svlsr_n_u8_x(pg, i1, 4), i0, 4), 0x3FU);
	const svuint8_t o2 = svand_n_u8_x(pg, svsli_n_u8(svlsr_n_u8_x(pg, i2, 6), i1, 2), 0x3FU);
	const svuint8_t o3 = svand_n_u8_x(pg, i2, 0x3FU);

	return svcreate4_u8(o0, o1, o2, o3);
}

static BASE64_FORCE_INLINE svuint8_t
enc_map_vl16 (const svbool_t    pg,
              const svuint8_t   v,
              const svuint8x2_t tlo,
              const svuint8x2_t thi)
{
	const svuint8_t lo = svtbl2_u8(tlo, v);
	const svuint8_t hi = svtbl2_u8(thi, svsub_n_u8_x(pg, v, 32U));

	return svorr_u8_x(pg, lo, hi);
}

static BASE64_FORCE_INLINE void
enc_loop_sve2_vl16_inner (struct base64_params *p,
                          const svuint8x2_t     tlo,
                          const svuint8x2_t     thi)
{
	const svbool_t pg = svptrue_b8();
	const svuint8x3_t in = svld3_u8(pg, p->src.buf);
	const svuint8x4_t idx = enc_reshuffle_sve2(pg, in);

	const svuint8_t o0 = enc_map_vl16(pg, svget4_u8(idx, 0), tlo, thi);
	const svuint8_t o1 = enc_map_vl16(pg, svget4_u8(idx, 1), tlo, thi);
	const svuint8_t o2 = enc_map_vl16(pg, svget4_u8(idx, 2), tlo, thi);
	const svuint8_t o3 = enc_map_vl16(pg, svget4_u8(idx, 3), tlo, thi);

	svst4_u8(pg, p->dst.buf, svcreate4_u8(o0, o1, o2, o3));

	p->src.buf += 48;
	p->dst.buf += 64;
}

static BASE64_FORCE_INLINE void
enc_loop_sve2_vl32_inner (struct base64_params *p,
                          const svuint8x2_t     tbl)
{
	const svbool_t pg = svptrue_b8();
	const svuint8x3_t in = svld3_u8(pg, p->src.buf);
	const svuint8x4_t idx = enc_reshuffle_sve2(pg, in);

	const svuint8_t o0 = svtbl2_u8(tbl, svget4_u8(idx, 0));
	const svuint8_t o1 = svtbl2_u8(tbl, svget4_u8(idx, 1));
	const svuint8_t o2 = svtbl2_u8(tbl, svget4_u8(idx, 2));
	const svuint8_t o3 = svtbl2_u8(tbl, svget4_u8(idx, 3));

	svst4_u8(pg, p->dst.buf, svcreate4_u8(o0, o1, o2, o3));

	p->src.buf += svcntb() * 3;
	p->dst.buf += svcntb() * 4;
}

static BASE64_FORCE_INLINE void
enc_loop_sve2 (struct base64_params *p)
{
	const size_t vl = svcntb();
	const size_t rounds = p->src.len / (vl * 3);

	if (rounds == 0) {
		return;
	}

	if (vl >= 32) {
		// 256-bit+ SVE2: the 64-byte table fits in at most two vectors.
		const svuint8_t t0 = svld1_u8(svwhilelt_b8_u64(0, 64), base64_table_enc_6bit);
		const svuint8_t t1 = (vl < 64)
			? svld1_u8(svwhilelt_b8_u64(vl, 64), base64_table_enc_6bit + vl)
			: svdup_n_u8(0U);
		const svuint8x2_t tbl = svcreate2_u8(t0, t1);

		for (size_t i = rounds; i > 0; i--) {
			enc_loop_sve2_vl32_inner(p, tbl);
		}
		return;
	}

	// 128-bit SVE2 (vl == 16): split the 64-byte table into two 32-byte pairs.
	const svbool_t pg = svptrue_b8();
	const svuint8x2_t tlo = svcreate2_u8(
		svld1_u8(pg, base64_table_enc_6bit),
		svld1_u8(pg, base64_table_enc_6bit + 16)
	);
	const svuint8x2_t thi = svcreate2_u8(
		svld1_u8(pg, base64_table_enc_6bit + 32),
		svld1_u8(pg, base64_table_enc_6bit + 48)
	);

	for (size_t i = rounds / 2; i > 0; i--) {
		enc_loop_sve2_vl16_inner(p, tlo, thi);
		enc_loop_sve2_vl16_inner(p, tlo, thi);
	}

	if (rounds & 1) {
		enc_loop_sve2_vl16_inner(p, tlo, thi);
	}
}
