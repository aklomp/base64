#pragma once

#include <stddef.h>
#include <immintrin.h>

#include "enc_reshuffle_translate.h"

static BASE64_FORCE_INLINE void
enc_loop_avx512_inner (struct akbase64_params *p)
{
	// Load input.
	__m512i src = _mm512_loadu_si512((__m512i *) p->src.buf);

	// Reshuffle, translate, store.
	src = enc_reshuffle_translate(src);
	_mm512_storeu_si512((__m512i *) p->dst.buf, src);

	p->src.buf += 48;
	p->dst.buf += 64;
}

static BASE64_FORCE_INLINE void
enc_loop_avx512 (struct akbase64_params *p)
{
	if (p->src.len < 64) {
		return;
	}

	// Process blocks of 48 bytes at a time. Because blocks are loaded 64
	// bytes at a time, ensure that there will be at least 16 remaining
	// bytes after the last round, so that the final read will not pass
	// beyond the bounds of the input buffer.
	const size_t rounds = (p->src.len - 16) / 48;

	for (size_t i = rounds / 8; i > 0; i--) {
		enc_loop_avx512_inner(p);
		enc_loop_avx512_inner(p);
		enc_loop_avx512_inner(p);
		enc_loop_avx512_inner(p);
		enc_loop_avx512_inner(p);
		enc_loop_avx512_inner(p);
		enc_loop_avx512_inner(p);
		enc_loop_avx512_inner(p);
	}

	if ((rounds & 7) >= 4) {
		enc_loop_avx512_inner(p);
		enc_loop_avx512_inner(p);
		enc_loop_avx512_inner(p);
		enc_loop_avx512_inner(p);
	}

	if ((rounds & 3) >= 2) {
		enc_loop_avx512_inner(p);
		enc_loop_avx512_inner(p);
	}

	if (rounds & 1) {
		enc_loop_avx512_inner(p);
	}
}
