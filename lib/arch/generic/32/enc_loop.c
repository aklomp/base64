static BASE64_FORCE_INLINE void
enc_loop_generic_32_inner (struct base64_params *p)
{
	uint32_t src;

	// Load input.
	memcpy(&src, p->src.buf, sizeof (src));

	// Reorder to 32-bit big-endian, if not already in that format. The
	// workset must be in big-endian, otherwise the shifted bits do not
	// carry over properly among adjacent bytes.
	src = BASE64_HTOBE32(src);

	// Two indices for the 12-bit lookup table.
	const size_t index0 = (src >> 20) & 0xFFFU;
	const size_t index1 = (src >>  8) & 0xFFFU;

	// Table lookup and store.
	memcpy(p->dst.buf + 0, base64_table_enc_12bit + index0, 2);
	memcpy(p->dst.buf + 2, base64_table_enc_12bit + index1, 2);

	p->src.buf += 3;
	p->dst.buf += 4;
}

static BASE64_FORCE_INLINE void
enc_loop_generic_32 (struct base64_params *p)
{
	if (p->src.len < 4) {
		return;
	}

	// Process blocks of 3 bytes at a time. Because blocks are loaded 4
	// bytes at a time, ensure that there will be at least one remaining
	// byte after the last round, so that the final read will not pass
	// beyond the bounds of the input buffer:
	size_t rounds = (p->src.len - 1) / 3;

	p->src.len -= rounds * 3;	// 3 bytes consumed per round
	p->dst.len += rounds * 4;	// 4 bytes produced per round

	do {
		if (rounds >= 8) {
			enc_loop_generic_32_inner(p);
			enc_loop_generic_32_inner(p);
			enc_loop_generic_32_inner(p);
			enc_loop_generic_32_inner(p);
			enc_loop_generic_32_inner(p);
			enc_loop_generic_32_inner(p);
			enc_loop_generic_32_inner(p);
			enc_loop_generic_32_inner(p);
			rounds -= 8;
			continue;
		}
		if (rounds >= 4) {
			enc_loop_generic_32_inner(p);
			enc_loop_generic_32_inner(p);
			enc_loop_generic_32_inner(p);
			enc_loop_generic_32_inner(p);
			rounds -= 4;
			continue;
		}
		if (rounds >= 2) {
			enc_loop_generic_32_inner(p);
			enc_loop_generic_32_inner(p);
			rounds -= 2;
			continue;
		}
		enc_loop_generic_32_inner(p);
		break;

	} while (rounds > 0);
}
