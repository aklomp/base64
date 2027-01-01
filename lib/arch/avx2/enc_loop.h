#pragma once

#include <immintrin.h>

#include "enc_reshuffle.h"
#include "enc_translate.h"

static BASE64_FORCE_INLINE void
enc_loop_avx2_inner_first (struct akbase64_params *p)
{
	// First load is done at s - 0 to not get a segfault.
	__m256i src = _mm256_loadu_si256((__m256i *) p->src.buf);

	// Shift by 4 bytes, as required by enc_reshuffle.
	src = _mm256_permutevar8x32_epi32(src, _mm256_setr_epi32(0, 0, 1, 2, 3, 4, 5, 6));

	// Reshuffle, translate, store.
	src = enc_reshuffle(src);
	src = enc_translate(src);
	_mm256_storeu_si256((__m256i *) p->dst.buf, src);

	// Subsequent loads will be done at s - 4, set pointer for next round.
	p->src.buf += 20;
	p->dst.buf += 32;
}

static BASE64_FORCE_INLINE void
enc_loop_avx2_inner (struct akbase64_params *p)
{
	// Load input.
	__m256i src = _mm256_loadu_si256((__m256i *) p->src.buf);

	// Reshuffle, translate, store.
	src = enc_reshuffle(src);
	src = enc_translate(src);
	_mm256_storeu_si256((__m256i *) p->dst.buf, src);

	p->src.buf += 24;
	p->dst.buf += 32;
}

static BASE64_FORCE_INLINE void
enc_loop_avx2 (struct akbase64_params *p)
{
	if (p->src.len < 32) {
		return;
	}

	// Process blocks of 24 bytes at a time. Because blocks are loaded 32
	// bytes at a time an offset of -4, ensure that there will be at least
	// 4 remaining bytes after the last round, so that the final read will
	// not pass beyond the bounds of the input buffer.
	size_t rounds = (p->src.len - 4) / 24;

	// The first loop iteration requires special handling to ensure that
	// the read, which is done at an offset, does not underflow the buffer.
	enc_loop_avx2_inner_first(p);
	rounds--;

	for (size_t i = rounds / 8; i > 0; i--) {
		enc_loop_avx2_inner(p);
		enc_loop_avx2_inner(p);
		enc_loop_avx2_inner(p);
		enc_loop_avx2_inner(p);
		enc_loop_avx2_inner(p);
		enc_loop_avx2_inner(p);
		enc_loop_avx2_inner(p);
		enc_loop_avx2_inner(p);
	}

	if ((rounds & 7) >= 4) {
		enc_loop_avx2_inner(p);
		enc_loop_avx2_inner(p);
		enc_loop_avx2_inner(p);
		enc_loop_avx2_inner(p);
	}

	if ((rounds & 3) >= 2) {
		enc_loop_avx2_inner(p);
		enc_loop_avx2_inner(p);
	}

	if (rounds & 1) {
		enc_loop_avx2_inner(p);
	}

	// Add the offset back.
	p->src.buf += 4;
}
