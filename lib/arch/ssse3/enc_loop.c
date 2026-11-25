static BASE64_FORCE_INLINE void
enc_loop_ssse3_inner (struct base64_params *p)
{
	// Load input.
	__m128i str = _mm_loadu_si128((__m128i *) p->src.buf);

	// Reshuffle.
	str = enc_reshuffle(str);

	// Translate reshuffled bytes to the Base64 alphabet.
	str = enc_translate(str);

	// Store.
	_mm_storeu_si128((__m128i *) p->dst.buf, str);

	p->src.buf += 12;
	p->dst.buf += 16;
}

static BASE64_FORCE_INLINE void
enc_loop_ssse3 (struct base64_params *p)
{
	if (p->src.len < 16) {
		return;
	}

	// Process blocks of 12 bytes at a time. Because blocks are loaded 16
	// bytes at a time, ensure that there will be at least 4 remaining
	// bytes after the last round, so that the final read will not pass
	// beyond the bounds of the input buffer.
	size_t rounds = (p->src.len - 4) / 12;

	p->src.len -= rounds * 12;	// 12 bytes consumed per round
	p->dst.len += rounds * 16;	// 16 bytes produced per round

	do {
		if (rounds >= 8) {
			enc_loop_ssse3_inner(p);
			enc_loop_ssse3_inner(p);
			enc_loop_ssse3_inner(p);
			enc_loop_ssse3_inner(p);
			enc_loop_ssse3_inner(p);
			enc_loop_ssse3_inner(p);
			enc_loop_ssse3_inner(p);
			enc_loop_ssse3_inner(p);
			rounds -= 8;
			continue;
		}
		if (rounds >= 4) {
			enc_loop_ssse3_inner(p);
			enc_loop_ssse3_inner(p);
			enc_loop_ssse3_inner(p);
			enc_loop_ssse3_inner(p);
			rounds -= 4;
			continue;
		}
		if (rounds >= 2) {
			enc_loop_ssse3_inner(p);
			enc_loop_ssse3_inner(p);
			rounds -= 2;
			continue;
		}
		enc_loop_ssse3_inner(p);
		break;

	} while (rounds > 0);
}
