#pragma once

#include <stddef.h>
#include <arm_neon.h>

#include "enc_reshuffle.h"

static BASE64_FORCE_INLINE void
enc_loop_neon64_inner (struct akbase64_params *p, const uint8x16x4_t tbl_enc)
{
	// Load 48 bytes and deinterleave.
	uint8x16x3_t src = vld3q_u8(p->src.buf);

	// Divide the bits of three input bytes over four output bytes.
	uint8x16x4_t out = enc_reshuffle(src);

	// The bits have now been shifted to the right locations;
	// translate their values 0..63 to the Base64 alphabet.
	// Use a 64-byte table lookup.
	out.val[0] = vqtbl4q_u8(tbl_enc, out.val[0]);
	out.val[1] = vqtbl4q_u8(tbl_enc, out.val[1]);
	out.val[2] = vqtbl4q_u8(tbl_enc, out.val[2]);
	out.val[3] = vqtbl4q_u8(tbl_enc, out.val[3]);

	// Interleave and store the output.
	vst4q_u8(p->dst.buf, out);

	p->src.buf += 48;
	p->dst.buf += 64;
}

static BASE64_FORCE_INLINE void
enc_loop_neon64 (struct akbase64_params *p)
{
	const size_t rounds = p->src.len / 48;

	// Load the encoding table.
	const uint8x16x4_t tbl_enc = vld1q_u8_x4(akbase64_table_enc_6bit);

	for (size_t i = rounds / 8; i > 0; i--) {
		enc_loop_neon64_inner(p, tbl_enc);
		enc_loop_neon64_inner(p, tbl_enc);
		enc_loop_neon64_inner(p, tbl_enc);
		enc_loop_neon64_inner(p, tbl_enc);
		enc_loop_neon64_inner(p, tbl_enc);
		enc_loop_neon64_inner(p, tbl_enc);
		enc_loop_neon64_inner(p, tbl_enc);
		enc_loop_neon64_inner(p, tbl_enc);
	}

	if ((rounds & 7) >= 4) {
		enc_loop_neon64_inner(p, tbl_enc);
		enc_loop_neon64_inner(p, tbl_enc);
		enc_loop_neon64_inner(p, tbl_enc);
		enc_loop_neon64_inner(p, tbl_enc);
	}

	if ((rounds & 3) >= 2) {
		enc_loop_neon64_inner(p, tbl_enc);
		enc_loop_neon64_inner(p, tbl_enc);
	}

	if (rounds & 1) {
		enc_loop_neon64_inner(p, tbl_enc);
	}
}
