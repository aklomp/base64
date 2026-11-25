static BASE64_FORCE_INLINE void
enc_loop_neon64_inner (struct base64_params *p, const uint8x16x4_t tbl_enc)
{
	// Load 48 bytes and deinterleave:
	uint8x16x3_t src = vld3q_u8(p->src.buf);

	// Divide bits of three input bytes over four output bytes:
	uint8x16x4_t out = enc_reshuffle(src);

	// The bits have now been shifted to the right locations;
	// translate their values 0..63 to the Base64 alphabet.
	// Use a 64-byte table lookup:
	out.val[0] = vqtbl4q_u8(tbl_enc, out.val[0]);
	out.val[1] = vqtbl4q_u8(tbl_enc, out.val[1]);
	out.val[2] = vqtbl4q_u8(tbl_enc, out.val[2]);
	out.val[3] = vqtbl4q_u8(tbl_enc, out.val[3]);

	// Interleave and store output:
	vst4q_u8(p->dst.buf, out);

	p->src.buf += 48;
	p->dst.buf += 64;
}

static BASE64_FORCE_INLINE void
enc_loop_neon64 (struct base64_params *p)
{
	size_t rounds = p->src.len / 48;

	p->src.len -= rounds * 48;	// 48 bytes consumed per round
	p->dst.len += rounds * 64;	// 64 bytes produced per round

	// Load the encoding table:
	const uint8x16x4_t tbl_enc = load_64byte_table(base64_table_enc_6bit);

	while (rounds > 0) {
		if (rounds >= 8) {
			enc_loop_neon64_inner(p, tbl_enc);
			enc_loop_neon64_inner(p, tbl_enc);
			enc_loop_neon64_inner(p, tbl_enc);
			enc_loop_neon64_inner(p, tbl_enc);
			enc_loop_neon64_inner(p, tbl_enc);
			enc_loop_neon64_inner(p, tbl_enc);
			enc_loop_neon64_inner(p, tbl_enc);
			enc_loop_neon64_inner(p, tbl_enc);
			rounds -= 8;
			continue;
		}
		if (rounds >= 4) {
			enc_loop_neon64_inner(p, tbl_enc);
			enc_loop_neon64_inner(p, tbl_enc);
			enc_loop_neon64_inner(p, tbl_enc);
			enc_loop_neon64_inner(p, tbl_enc);
			rounds -= 4;
			continue;
		}
		if (rounds >= 2) {
			enc_loop_neon64_inner(p, tbl_enc);
			enc_loop_neon64_inner(p, tbl_enc);
			rounds -= 2;
			continue;
		}
		enc_loop_neon64_inner(p, tbl_enc);
		break;
	}
}
