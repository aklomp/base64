#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <arm_neon.h>

static BASE64_FORCE_INLINE bool
is_nonzero (const uint8x16_t v)
{
	uint64_t u64;
	const uint64x2_t v64 = vreinterpretq_u64_u8(v);
	const uint32x2_t v32 = vqmovn_u64(v64);

	vst1_u64(&u64, vreinterpret_u64_u32(v32));
	return u64 != 0;
}

static BASE64_FORCE_INLINE uint8x16_t
delta_lookup (const uint8x16_t v)
{
	const uint8x8_t lut = {
		0, 16, 19, 4, (uint8_t) -65, (uint8_t) -65, (uint8_t) -71, (uint8_t) -71,
	};

	return vcombine_u8(
		vtbl1_u8(lut, vget_low_u8(v)),
		vtbl1_u8(lut, vget_high_u8(v)));
}

static BASE64_FORCE_INLINE uint8x16_t
dec_loop_neon32_lane (uint8x16_t *lane)
{
	// See the SSSE3 decoder for an explanation of the algorithm.
	const uint8x16_t lut_lo = {
		0x15, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11,
		0x11, 0x11, 0x13, 0x1A, 0x1B, 0x1B, 0x1B, 0x1A
	};

	const uint8x16_t lut_hi = {
		0x10, 0x10, 0x01, 0x02, 0x04, 0x08, 0x04, 0x08,
		0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10
	};

	const uint8x16_t mask_0F = vdupq_n_u8(0x0F);
	const uint8x16_t mask_2F = vdupq_n_u8(0x2F);

	const uint8x16_t hi_nibbles = vshrq_n_u8(*lane, 4);
	const uint8x16_t lo_nibbles = vandq_u8(*lane, mask_0F);
	const uint8x16_t eq_2F      = vceqq_u8(*lane, mask_2F);

	const uint8x16_t hi = vqtbl1q_u8(lut_hi, hi_nibbles);
	const uint8x16_t lo = vqtbl1q_u8(lut_lo, lo_nibbles);

	// Now simply add the delta values to the input.
	*lane = vaddq_u8(*lane, delta_lookup(vaddq_u8(eq_2F, hi_nibbles)));

	// Return the validity mask.
	return vandq_u8(lo, hi);
}

static BASE64_FORCE_INLINE bool
dec_loop_neon32_inner (struct akbase64_params *p)
{
	uint8x16x3_t dec;

	// Load 64 bytes and deinterleave.
	uint8x16x4_t str = vld4q_u8(p->src.buf);

	// Decode each lane, collect a mask of invalid inputs.
	const uint8x16_t classified
		= dec_loop_neon32_lane(&str.val[0])
		| dec_loop_neon32_lane(&str.val[1])
		| dec_loop_neon32_lane(&str.val[2])
		| dec_loop_neon32_lane(&str.val[3]);

	// Check for invalid input: if any of the delta values are zero, fall
	// back on bytewise code to do error checking and reporting.
	if (is_nonzero(classified)) {
		return false;
	}

	// Compress four bytes into three.
	dec.val[0] = vsliq_n_u8(vshrq_n_u8(str.val[1], 4), str.val[0], 2);
	dec.val[1] = vsliq_n_u8(vshrq_n_u8(str.val[2], 2), str.val[1], 4);
	dec.val[2] = vsliq_n_u8(str.val[3], str.val[2], 6);

	// Interleave and store the decoded result.
	vst3q_u8(p->dst.buf, dec);

	p->src.buf += 64;
	p->dst.buf += 48;

	return true;
}

static BASE64_FORCE_INLINE void
dec_loop_neon32 (struct akbase64_params *p)
{
	if (p->src.len < 64) {
		return;
	}

	// Process blocks of 64 bytes per round. Unlike the SSE codecs, no
	// extra trailing zero bytes are written, so it is not necessary to
	// reserve extra input bytes.
	const size_t rounds = p->src.len / 64;

	for (size_t i = rounds / 8; i > 0; i--) {
		if (!dec_loop_neon32_inner(p) ||
		    !dec_loop_neon32_inner(p) ||
		    !dec_loop_neon32_inner(p) ||
		    !dec_loop_neon32_inner(p) ||
		    !dec_loop_neon32_inner(p) ||
		    !dec_loop_neon32_inner(p) ||
		    !dec_loop_neon32_inner(p) ||
		    !dec_loop_neon32_inner(p)) {
			return;
		}
	}

	if ((rounds & 7) >= 4) {
		if (!dec_loop_neon32_inner(p) ||
		    !dec_loop_neon32_inner(p) ||
		    !dec_loop_neon32_inner(p) ||
		    !dec_loop_neon32_inner(p)) {
			return;
		}
	}

	if ((rounds & 3) >= 2) {
		if (!dec_loop_neon32_inner(p) ||
		    !dec_loop_neon32_inner(p)) {
			return;
		}
	}

	if (rounds & 1) {
		dec_loop_neon32_inner(p);
	}
}
