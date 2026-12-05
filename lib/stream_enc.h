#pragma once

#include <stdint.h>
#include <stddef.h>

#include "env.h"
#include "codecs.h"
#include "tables/tables.h"

// This function represents a generic Base64 stream encoder. A stream encoder
// can be re-entered and will resume processing from its previous position.
// Generic means that this function takes up to two function pointers to
// architecture-specific acceleration functions. It calls these functions
// whenever the source buffer is aligned to an input byte triplet, so that big
// blocks of data can be processed more efficiently. This function, and the
// functions passed to it as pointers, must be inlined by the compiler to reach
// full performance. The generated fully inlined function is specialized for a
// certain architecture.
static BASE64_FORCE_INLINE void
stream_enc (struct base64_state *state,
            const char          *src,
            size_t               src_len,
            char                *dst,
            size_t              *dst_len,
            void (* accel1_fn) (struct base64_params *),
            void (* accel2_fn) (struct base64_params *))
{
	// For efficiency, create a local stack copy of the given parameters.
	// The user's variables live at some arbitrary and unpredictable
	// location in memory, which forces the compiler to generate memory
	// access instructions to update them. If those variables are used in
	// the hot loop, the pointer indirection slows things down.
	// If we create local copies, the compiler can generate better code
	// because it knows exactly where the variables are stored relative to
	// the code. The values are copied back to the original locations when
	// the function returns.
	struct base64_params p = {
		.state   = state,
		.src.buf = (const uint8_t *) src,
		.src.len = src_len,
		.dst.buf = (uint8_t *) dst,
	};

	// Also make local copies of some state structure members.
	struct base64_state st = {
		.bytes = state->bytes,
		.carry = state->carry,
	};

	// Encode three bytes (a "triplet") into four 6-bit numbers.
	//  in[0] = 00111111
	//  in[1] = 00112222
	//  in[2] = 00222233
	//  in[3] = 00333333

	// Set up a re-enterable loop that stores the position inside the
	// triplet of the next input byte (first, second or third) in the state
	// structure, so that processing can resume from the previous position
	// when the function is called with new data. Jump straight to the
	// handler for that byte and loop branchlessly from there.
	switch (st.bytes)
	{
		case 0:
			// The next input byte is the first of a triplet. Call
			// the architecture-specific acceleration function(s)
			// to efficiently encode as many triplets as possible.
			// Expect the compiler to inline the entire function(s)
			// at this location. The functions are responsible for
			// updating the source and destination pointers
			// according to how much they have processed.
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
		// Legal! The code inside the loop is a bytewise encoder that
		// processes the tail of the input buffer.
		for (;;)
		{
			// Yield if there is no more input data.
			if (p.src.len == 0) {
				break;
			}

			// Generate the first output byte from the first byte
			// of the triplet.
			*p.dst.buf++ = base64_table_enc_6bit[*p.src.buf >> 2];
			st.carry = (*p.src.buf << 4) & 0x30U;
			st.bytes = 1;
			p.src.buf++;
			p.src.len--;

			// Deliberate fallthrough.
			BASE64_FALLTHROUGH

		case 1:
			// Yield if there is no more input data.
			if (p.src.len == 0) {
				break;
			}

			// Generate the second output byte from the carry value
			// of the first byte and part of the second byte.
			*p.dst.buf++ = base64_table_enc_6bit[st.carry | (*p.src.buf >> 4)];
			st.carry = (*p.src.buf << 2) & 0x3CU;
			st.bytes = 2;
			p.src.buf++;
			p.src.len--;

			// Deliberate fallthrough.
			BASE64_FALLTHROUGH

		case 2:
			// Yield if there is no more input data.
			if (p.src.len == 0) {
				break;
			}

			// Generate the third and fourth output bytes from the
			// carry value of the second byte and the third byte.
			*p.dst.buf++ = base64_table_enc_6bit[st.carry | (*p.src.buf >> 6)];
			*p.dst.buf++ = base64_table_enc_6bit[*p.src.buf & 0x3FU];
			st.bytes = 0;
			p.src.buf++;
			p.src.len--;
		}
	}

	// Update the state variables with the temporaries.
	state->bytes = st.bytes;
	state->carry = st.carry;

	// Calculate the number of bytes written to the destination buffer.
	*dst_len = p.dst.buf - (uint8_t *) dst;
}

// This function is used as a stub when a certain encoder is not compiled in.
// It discards the inputs and returns zero output bytes.
static inline void
stream_enc_stub (struct base64_state *state,
                 const char          *src,
                 size_t               src_len,
                 char                *dst,
                 size_t              *dst_len)
{
	(void) state;
	(void) src;
	(void) src_len;
	(void) dst;

	*dst_len = 0;
}
