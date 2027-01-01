#pragma once

#include <stdbool.h>
#include <immintrin.h>

#include "dec_reshuffle.h"

static BASE64_FORCE_INLINE bool
dec_loop_avx2_inner (struct akbase64_params *p)
{
	const __m256i lut_lo = _mm256_setr_epi8(
		0x15, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11,
		0x11, 0x11, 0x13, 0x1A, 0x1B, 0x1B, 0x1B, 0x1A,
		0x15, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11,
		0x11, 0x11, 0x13, 0x1A, 0x1B, 0x1B, 0x1B, 0x1A);

	const __m256i lut_hi = _mm256_setr_epi8(
		0x10, 0x10, 0x01, 0x02, 0x04, 0x08, 0x04, 0x08,
		0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
		0x10, 0x10, 0x01, 0x02, 0x04, 0x08, 0x04, 0x08,
		0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10);

	const __m256i lut_roll = _mm256_setr_epi8(
		0,  16,  19,   4, -65, -65, -71, -71,
		0,   0,   0,   0,   0,   0,   0,   0,
		0,  16,  19,   4, -65, -65, -71, -71,
		0,   0,   0,   0,   0,   0,   0,   0);

	const __m256i mask_2F = _mm256_set1_epi8(0x2F);

	// Load input.
	__m256i str = _mm256_loadu_si256((__m256i *) p->src.buf);

	// See the SSSE3 decoder for an explanation of the algorithm.
	const __m256i hi_nibbles = _mm256_and_si256(_mm256_srli_epi32(str, 4), mask_2F);
	const __m256i lo_nibbles = _mm256_and_si256(str, mask_2F);
	const __m256i hi         = _mm256_shuffle_epi8(lut_hi, hi_nibbles);
	const __m256i lo         = _mm256_shuffle_epi8(lut_lo, lo_nibbles);

	if (!_mm256_testz_si256(lo, hi)) {
		return false;
	}

	const __m256i eq_2F = _mm256_cmpeq_epi8(str, mask_2F);
	const __m256i roll  = _mm256_shuffle_epi8(lut_roll, _mm256_add_epi8(eq_2F, hi_nibbles));

	// Now simply add the delta values to the input.
	str = _mm256_add_epi8(str, roll);

	// Reshuffle the input to packed 12-byte output format.
	str = dec_reshuffle(str);

	// Store the output.
	_mm256_storeu_si256((__m256i *) p->dst.buf, str);

	p->src.buf += 32;
	p->dst.buf += 24;

	return true;
}

static BASE64_FORCE_INLINE void
dec_loop_avx2 (struct akbase64_params *p)
{
	if (p->src.len < 45) {
		return;
	}

	// Process blocks of 32 bytes per round. Because 8 extra zero bytes are
	// written after the output, ensure that there will be at least 13
	// bytes of input data left to cover the gap. (11 data bytes and up to
	// two end-of-string markers.)
	const size_t rounds = (p->src.len - 13) / 32;

	for (size_t i = rounds / 8; i > 0; i--) {
		if (!dec_loop_avx2_inner(p) ||
		    !dec_loop_avx2_inner(p) ||
		    !dec_loop_avx2_inner(p) ||
		    !dec_loop_avx2_inner(p) ||
		    !dec_loop_avx2_inner(p) ||
		    !dec_loop_avx2_inner(p) ||
		    !dec_loop_avx2_inner(p) ||
		    !dec_loop_avx2_inner(p)) {
			return;
		}
	}

	if ((rounds & 7) >= 4) {
		if (!dec_loop_avx2_inner(p) ||
		    !dec_loop_avx2_inner(p) ||
		    !dec_loop_avx2_inner(p) ||
		    !dec_loop_avx2_inner(p)) {
			return;
		}
	}

	if ((rounds & 3) >= 2) {
		if (!dec_loop_avx2_inner(p) ||
		    !dec_loop_avx2_inner(p)) {
			return;
		}
	}

	if (rounds & 1) {
		dec_loop_avx2_inner(p);
	}
}
