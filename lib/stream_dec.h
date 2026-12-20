#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#include "env.h"
#include "codecs.h"
#include "tables/tables.h"

/// Handle byte 2 (the third byte) of a Base64-encoded quad. This byte can
/// either be a valid Base64 character, or it can be a padding character, '='.
///
/// \param[in,out] p  Valid pointer to the parameters structure.
/// \param[in,out] st Valid pointer to the stream decoder state structure.
///
/// \retval true  The byte is valid.
/// \retval false The byte is invalid.
static BASE64_FORCE_INLINE bool
handle_byte_2 (struct akbase64_params *p,
               struct akbase64_state  *st)
{
	// Fetch and decode the byte.
	const uint8_t q = akbase64_table_dec_8bit[*p->src.buf];

	// Check the input character.
	switch (q) {
	case 255:
		// Invalid input regardless of EOF state. Abort.
		return false;

	case 254:
		// The input character is the padding character. This character
		// can be invalid if a state flag forbids it.
		if (st->flags & AKBASE64_FLAG_DEC_REJECT_PADDING) {
			return false;
		}

		// Set the "almost EOF" flag to signal that the fourth byte in
		// the quad must be the padding character.
		st->flags |= AKBASE64_FLAG_ALMOST_EOF;
		break;

	default:
		// The input character is a regular Base64 character.
		*p->dst.buf++ = st->carry | (q >> 2);
		st->carry = q << 6;
		break;
	}

	// Move to the next byte.
	st->bytes = 3;
	p->src.buf++;
	p->src.len--;

	return true;
}

/// Handle byte 3 (the fourth byte) of a Base64-encoded quad. This byte can
/// either be a valid Base64 character, or it can be a padding character. If
/// the previous byte was a padding character, this byte must also be one.
///
/// \param[in,out] p  Valid pointer to the parameters structure.
/// \param[in,out] st Valid pointer to the stream decoder state structure.
///
/// \retval true  The byte is valid.
/// \retval false The byte is invalid.
static BASE64_FORCE_INLINE bool
handle_byte_3 (struct akbase64_params *p,
               struct akbase64_state  *st)
{
	// Fetch and decode the byte.
	const uint8_t q = akbase64_table_dec_8bit[*p->src.buf];

	// If the "almost EOF" flag is set, this input character *must* be the
	// padding character.
	if (q != 254 && st->flags & AKBASE64_FLAG_ALMOST_EOF) {
		return false;
	}

	// Check the input character.
	switch (q) {
	case 255:
		// Invalid input regardless of EOF state. Abort.
		return false;

	case 254:
		// The input character is the padding character. This character
		// can be invalid if a state flag forbids it.
		if (st->flags & AKBASE64_FLAG_DEC_REJECT_PADDING) {
			return false;
		}

		// When the padding character appears in the last byte, it
		// always signals EOF.
		st->flags |= AKBASE64_FLAG_EOF;
		break;

	default:
		// The input character is a regular Base64 character.
		*p->dst.buf++ = st->carry | q;
		break;
	}

	// Move to the next byte.
	st->bytes = 0;
	p->src.buf++;
	p->src.len--;

	return true;
}

// This function represents a generic Base64 stream decoder. A stream decoder
// can be re-entered and will resume processing from its previous position.
// Generic means that this function takes up to two function pointers to
// architecture-specific acceleration functions. It calls these functions
// whenever the source buffer is aligned to an input byte quad, so that big
// blocks of data can be processed more efficiently. This function, and the
// functions passed to it as pointers, must be inlined by the compiler to reach
// full performance. The generated fully inlined function is specialized for a
// certain architecture.
// This function returns false when a decoding error is encountered, and true
// when no decoding error has occurred. If the EOF flag is set, the terminating
// stream padding has been encountered and the stream is considered finished.
static BASE64_FORCE_INLINE bool
stream_dec (struct akbase64_state *state,
            const uint8_t         *src,
            size_t                 src_len,
            uint8_t              **dst,
            void (* accel1_fn) (struct akbase64_params *),
            void (* accel2_fn) (struct akbase64_params *))
{
	bool ret = false;
	uint8_t q;

	// For efficiency, create a local stack copy of the given parameters.
	// The user's variables live at some arbitrary and unpredictable
	// location in memory, which forces the compiler to generate memory
	// access instructions to update them. If those variables are used in
	// the hot loop, the pointer indirection slows things down.
	// If we create local copies, the compiler can generate better code
	// because it knows exactly where the variables are stored relative to
	// the code. The values are copied back to the original locations when
	// the function returns.
	struct akbase64_params p = {
		.src.buf = src,
		.src.len = src_len,
		.dst.buf = *dst,
	};

	// Also make local copies of some state structure members.
	struct akbase64_state st = {
		.bytes = state->bytes,
		.carry = state->carry,
		.flags = state->flags,
	};

	// Return false if EOF has been reached and new bytes are incoming.
	if (st.flags & AKBASE64_FLAG_EOF && p.src.len > 0) {
		return false;
	}

	// Decode four 6-bit numbers (a "quad") into three bytes.
	//  out[0] = 11111122
	//  out[1] = 22223333
	//  out[2] = 33444444

	// Set up a re-enterable loop that stores the position inside the quad
	// of the next input byte (first, second, third or fourth) in the state
	// structure, so that processing can resume from the previous position
	// when the function is called with new data. Jump straight to the
	// handler for that byte and loop branchlessly from there.
	switch (st.bytes)
	{
		case 0:
			// The next input byte is the first of a quad. Call the
			// architecture-specific acceleration function(s) to
			// efficiently decode as many quads as possible.
			// Expect the compiler to inline the entire function(s)
			// at this location. The functions are responsible for
			// updating the source and destination pointers
			// according to how much they have processed.
			// If the functions encounter any padding characters or
			// input errors, they are expected to stop after the
			// last good quad, so that the bytewise code below can
			// take over to handle the situation.
			if (accel1_fn) {
				const uint8_t *src_orig = p.src.buf;

				// Call the acceleration function.
				accel1_fn(&p);

				// Update the source buffer length based on the
				// amount of source bytes consumed.
				p.src.len -= (p.src.buf - src_orig);
			}

			// If a second acceleration function is defined (with
			// less wide SIMD than the first one), invoke it here
			// as a secondary stage.
			if (accel2_fn) {
				const uint8_t *src_orig = p.src.buf;

				// Call the acceleration function.
				accel2_fn(&p);

				// Update the source buffer length based on the
				// amount of source bytes consumed.
				p.src.len -= (p.src.buf - src_orig);
			}

		// Duff's device, a for() loop inside a switch() statement.
		// Legal! The code inside the loop is a bytewise decoder that
		// processes the tail of the input buffer.
		for (;;)
		{
			// Yield with success if there is no more input data.
			if (p.src.len == 0) {
				ret = true;
				break;
			}

			// Fetch and decode the byte. Treat character '=' as
			// invalid for byte 0.
			if ((q = akbase64_table_dec_8bit[*p.src.buf]) >= 254) {
				break;
			}
			st.carry = q << 2;
			st.bytes = 1;
			p.src.buf++;
			p.src.len--;

			// Deliberate fallthrough.
			BASE64_FALLTHROUGH

		case 1:
			// Yield with success if there is no more input data.
			if (p.src.len == 0) {
				ret = true;
				break;
			}

			// Fetch and decode the byte. Treat character '=' as
			// invalid for byte 1.
			if ((q = akbase64_table_dec_8bit[*p.src.buf]) >= 254) {
				break;
			}
			*p.dst.buf++ = st.carry | (q >> 4);
			st.carry = q << 4;
			st.bytes = 2;
			p.src.buf++;
			p.src.len--;

			// Deliberate fallthrough.
			BASE64_FALLTHROUGH

		case 2:
			// Yield with success if there is no more input data.
			if (p.src.len == 0) {
				ret = true;
				break;
			}

			// Handle this byte in a separate function.
			if (!handle_byte_2(&p, &st)) {
				break;
			}

			// Deliberate fallthrough.
			BASE64_FALLTHROUGH

		case 3:
			// Yield with success if there is no more input data.
			if (p.src.len == 0) {
				ret = true;
				break;
			}

			// Handle this byte in a separate function.
			if (!handle_byte_3(&p, &st)) {
				break;
			}

			// Yield with false if the stream reached EOF but more
			// data is pending.
			if (st.flags & AKBASE64_FLAG_EOF && p.src.len > 0) {
				break;
			}
		}
	}

	// Update the state structure with the temporary copy.
	state->bytes = st.bytes;
	state->carry = st.carry;
	state->flags = st.flags;

	// If this function returns false to signal a decoding error, it always
	// means that the stream is considered invalid from here on.
	if (ret == false) {
		state->flags |= AKBASE64_FLAG_EOF;
	}

	// Update the destination buffer pointer.
	*dst = p.dst.buf;

	return ret;
}

// This function is used as a stub when a certain decoder is not compiled in.
// It discards the inputs and returns an invalid decoding result.
static inline bool
stream_dec_stub (struct akbase64_state *state,
                 const uint8_t         *src,
                 size_t                 src_len,
                 uint8_t              **dst)
{
	(void) state;
	(void) src;
	(void) src_len;
	(void) dst;

	return false;
}
