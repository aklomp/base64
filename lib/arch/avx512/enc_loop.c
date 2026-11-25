static BASE64_FORCE_INLINE void
enc_loop_avx512_inner (struct base64_params *p)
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
enc_loop_avx512 (struct base64_params *p)
{
	if (p->src.len < 64) {
		return;
	}

	// Process blocks of 48 bytes at a time. Because blocks are loaded 64
	// bytes at a time, ensure that there will be at least 24 remaining
	// bytes after the last round, so that the final read will not pass
	// beyond the bounds of the input buffer.
	size_t rounds = (p->src.len - 24) / 48;

	p->src.len -= rounds * 48;   // 48 bytes consumed per round
	p->dst.len += rounds * 64;   // 64 bytes produced per round

	while (rounds > 0) {
		if (rounds >= 8) {
			enc_loop_avx512_inner(p);
			enc_loop_avx512_inner(p);
			enc_loop_avx512_inner(p);
			enc_loop_avx512_inner(p);
			enc_loop_avx512_inner(p);
			enc_loop_avx512_inner(p);
			enc_loop_avx512_inner(p);
			enc_loop_avx512_inner(p);
			rounds -= 8;
			continue;
		}
		if (rounds >= 4) {
			enc_loop_avx512_inner(p);
			enc_loop_avx512_inner(p);
			enc_loop_avx512_inner(p);
			enc_loop_avx512_inner(p);
			rounds -= 4;
			continue;
		}
		if (rounds >= 2) {
			enc_loop_avx512_inner(p);
			enc_loop_avx512_inner(p);
			rounds -= 2;
			continue;
		}
		enc_loop_avx512_inner(p);
		break;
	}
}
