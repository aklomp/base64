#pragma once

#include <stdint.h>
#include <stddef.h>
#include <string.h>

#include "../../../tables/tables.h"

static BASE64_FORCE_INLINE void
enc_loop_generic_64_inner (struct akbase64_params *p)
{
	uint64_t src;

	// Load input.
	memcpy(&src, p->src.buf, sizeof (src));

	// Reorder to 64-bit big-endian, if not already in that format. The
	// workset must be in big-endian, otherwise the shifted bits do not
	// carry over properly among adjacent bytes.
	src = BASE64_HTOBE64(src);

	// Four indices for the 12-bit lookup table.
	const size_t index0 = (src >> 52) & 0xFFFU;
	const size_t index1 = (src >> 40) & 0xFFFU;
	const size_t index2 = (src >> 28) & 0xFFFU;
	const size_t index3 = (src >> 16) & 0xFFFU;

	// Table lookup and store.
	memcpy(p->dst.buf + 0, akbase64_table_enc_12bit + index0, 2);
	memcpy(p->dst.buf + 2, akbase64_table_enc_12bit + index1, 2);
	memcpy(p->dst.buf + 4, akbase64_table_enc_12bit + index2, 2);
	memcpy(p->dst.buf + 6, akbase64_table_enc_12bit + index3, 2);

	p->src.buf += 6;
	p->dst.buf += 8;
}

static BASE64_FORCE_INLINE void
enc_loop_generic_64 (struct akbase64_params *p)
{
	if (p->src.len < 8) {
		return;
	}

	// Process blocks of 6 bytes at a time. Because blocks are loaded 8
	// bytes at a time, ensure that there will be at least 2 remaining
	// bytes after the last round, so that the final read will not pass
	// beyond the bounds of the input buffer.
	const size_t rounds = (p->src.len - 2) / 6;

	for (size_t i = rounds / 8; i > 0; i--) {
		enc_loop_generic_64_inner(p);
		enc_loop_generic_64_inner(p);
		enc_loop_generic_64_inner(p);
		enc_loop_generic_64_inner(p);
		enc_loop_generic_64_inner(p);
		enc_loop_generic_64_inner(p);
		enc_loop_generic_64_inner(p);
		enc_loop_generic_64_inner(p);
	}

	if ((rounds & 7) >= 4) {
		enc_loop_generic_64_inner(p);
		enc_loop_generic_64_inner(p);
		enc_loop_generic_64_inner(p);
		enc_loop_generic_64_inner(p);
	}

	if ((rounds & 3) >= 2) {
		enc_loop_generic_64_inner(p);
		enc_loop_generic_64_inner(p);
	}

	if (rounds & 1) {
		enc_loop_generic_64_inner(p);
	}
}
