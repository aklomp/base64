#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>

#include "../../../tables/tables.h"

static BASE64_FORCE_INLINE bool
dec_loop_generic_32_inner (struct akbase64_params *p)
{
	const uint32_t str
		= akbase64_table_dec_32bit_d0[p->src.buf[0]]
		| akbase64_table_dec_32bit_d1[p->src.buf[1]]
		| akbase64_table_dec_32bit_d2[p->src.buf[2]]
		| akbase64_table_dec_32bit_d3[p->src.buf[3]];

#if BASE64_LITTLE_ENDIAN

	// LUTs for little-endian set MSB in case of invalid character.
	if (str & (UINT32_C(1) << 31)) {
		return false;
	}
#else
	// LUTs for big-endian set LSB in case of invalid character.
	if (str & UINT32_C(1)) {
		return false;
	}
#endif
	// Store the output.
	memcpy(p->dst.buf, &str, sizeof (str));

	p->src.buf += 4;
	p->dst.buf += 3;

	return true;
}

static BASE64_FORCE_INLINE void
dec_loop_generic_32 (struct akbase64_params *p)
{
	if (p->src.len < 8) {
		return;
	}

	// Process blocks of 4 bytes per round. Because one extra zero byte is
	// written after the output, ensure that there will be at least 4 bytes
	// of input data left to cover the gap. (Two data bytes and up to two
	// end-of-string markers.)
	const size_t rounds = (p->src.len - 4) / 4;

	for (size_t i = rounds / 8; i > 0; i--) {
		if (!dec_loop_generic_32_inner(p) ||
		    !dec_loop_generic_32_inner(p) ||
		    !dec_loop_generic_32_inner(p) ||
		    !dec_loop_generic_32_inner(p) ||
		    !dec_loop_generic_32_inner(p) ||
		    !dec_loop_generic_32_inner(p) ||
		    !dec_loop_generic_32_inner(p) ||
		    !dec_loop_generic_32_inner(p)) {
			return;
		}
	}

	if ((rounds & 7) >= 4) {
		if (!dec_loop_generic_32_inner(p) ||
		    !dec_loop_generic_32_inner(p) ||
		    !dec_loop_generic_32_inner(p) ||
		    !dec_loop_generic_32_inner(p)) {
			return;
		}
	}

	if ((rounds & 3) >= 2) {
		if (!dec_loop_generic_32_inner(p) ||
		    !dec_loop_generic_32_inner(p)) {
			return;
		}
	}

	if (rounds & 1) {
		dec_loop_generic_32_inner(p);
	}
}
