static BASE64_FORCE_INLINE int
dec_loop_generic_32_inner (struct base64_params *p, size_t *rounds)
{
	const uint32_t str
		= base64_table_dec_32bit_d0[p->src.buf[0]]
		| base64_table_dec_32bit_d1[p->src.buf[1]]
		| base64_table_dec_32bit_d2[p->src.buf[2]]
		| base64_table_dec_32bit_d3[p->src.buf[3]];

#if BASE64_LITTLE_ENDIAN

	// LUTs for little-endian set MSB in case of invalid character:
	if (str & UINT32_C(0x80000000)) {
		return 0;
	}
#else
	// LUTs for big-endian set LSB in case of invalid character:
	if (str & UINT32_C(1)) {
		return 0;
	}
#endif
	// Store the output:
	memcpy(p->dst.buf, &str, sizeof (str));

	p->src.buf += 4;
	p->dst.buf += 3;
	*rounds -= 1;

	return 1;
}

static inline void
dec_loop_generic_32 (struct base64_params *p)
{
	if (p->src.len < 8) {
		return;
	}

	// Process blocks of 4 bytes per round. Because one extra zero byte is
	// written after the output, ensure that there will be at least 4 bytes
	// of input data left to cover the gap. (Two data bytes and up to two
	// end-of-string markers.)
	size_t rounds = (p->src.len - 4) / 4;

	p->src.len -= rounds * 4;	// 4 bytes consumed per round
	p->dst.len += rounds * 3;	// 3 bytes produced per round

	do {
		if (rounds >= 8) {
			if (dec_loop_generic_32_inner(p, &rounds) &&
			    dec_loop_generic_32_inner(p, &rounds) &&
			    dec_loop_generic_32_inner(p, &rounds) &&
			    dec_loop_generic_32_inner(p, &rounds) &&
			    dec_loop_generic_32_inner(p, &rounds) &&
			    dec_loop_generic_32_inner(p, &rounds) &&
			    dec_loop_generic_32_inner(p, &rounds) &&
			    dec_loop_generic_32_inner(p, &rounds)) {
				continue;
			}
			break;
		}
		if (rounds >= 4) {
			if (dec_loop_generic_32_inner(p, &rounds) &&
			    dec_loop_generic_32_inner(p, &rounds) &&
			    dec_loop_generic_32_inner(p, &rounds) &&
			    dec_loop_generic_32_inner(p, &rounds)) {
				continue;
			}
			break;
		}
		if (rounds >= 2) {
			if (dec_loop_generic_32_inner(p, &rounds) &&
			    dec_loop_generic_32_inner(p, &rounds)) {
				continue;
			}
			break;
		}
		dec_loop_generic_32_inner(p, &rounds);
		break;

	} while (rounds > 0);

	// Adjust for any rounds that were skipped.
	p->src.len += rounds * 4;
	p->dst.len -= rounds * 3;
}
