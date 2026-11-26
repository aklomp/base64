// This function represents a generic Base64 stream decoder. A stream decoder
// can be re-entered and will resume processing from its previous position.
// Generic means that this function takes up to two function pointers to
// architecture-specific acceleration functions. It calls these functions
// whenever the source buffer is aligned to an input byte quad, so that big
// blocks of data can be processed more efficiently. This function, and the
// functions passed to it as pointers, must be inlined by the compiler to reach
// full performance. The generated fully inlined function is specialized for a
// certain architecture.
// This function returns 0/false when a decoding error is encountered, and
// 1/true when no decoding error has occurred. If the `eof` member in the state
// structure is set to BASE64_EOF, the terminating stream padding has been
// encountered and the stream is considered finished.
static BASE64_FORCE_INLINE int
stream_dec (struct base64_state *state,
            const char          *src,
            size_t               src_len,
            char                *dst,
            size_t              *dst_len,
            void (* accel1_fn) (struct base64_params *),
            void (* accel2_fn) (struct base64_params *))
{
	int ret = 0;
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
	struct base64_params p = {
		.state   = state,
		.src.buf = (const uint8_t *) src,
		.src.len = src_len,
		.dst.buf = (uint8_t *) dst,
	};

	// Also make local copies of some state structure members.
	struct base64_state st;
	st.eof = state->eof;
	st.bytes = state->bytes;
	st.carry = state->carry;

	// If we previously saw an EOF or an invalid character, bail out.
	if (st.eof) {
		*dst_len = 0;
		ret = 0;
		// If there was a trailing '=' to check, check it:
		if (p.src.len && (st.eof == BASE64_AEOF)) {
			state->bytes = 0;
			state->eof = BASE64_EOF;
			ret = ((base64_table_dec_8bit[*p.src.buf++] == 254) && (p.src.len == 1)) ? 1 : 0;
		}
		return ret;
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
			// updating the source and destination pointers/lengths
			// according to how much they have processed.
			// If the functions encounter any padding characters or
			// input errors, they are expected to stop after the
			// last good quad, so that the bytewise code below can
			// take over to handle the situation.
			if (accel1_fn) {
				accel1_fn(&p);
			}

			// If a second acceleration function is defined (with
			// less wide SIMD than the first one), invoke it here
			// as a secondary stage.
			if (accel2_fn) {
				accel2_fn(&p);
			}

		// Duff's device, a for() loop inside a switch() statement.
		// Legal! The code inside the loop is a bytewise decoder that
		// processes the tail of the input buffer.
		for (;;)
		{
			// Yield with success if there is no more input data.
			if (p.src.len-- == 0) {
				ret = 1;
				break;
			}

			// Fetch and decode the byte.
			if ((q = base64_table_dec_8bit[*p.src.buf++]) >= 254) {
				st.eof = BASE64_EOF;
				// Treat character '=' as invalid for byte 0.
				break;
			}
			st.carry = q << 2;
			st.bytes = 1;

			// Deliberate fallthrough.
			BASE64_FALLTHROUGH

		case 1:
			// Yield with success if there is no more input data.
			if (p.src.len-- == 0) {
				ret = 1;
				break;
			}

			// Fetch and decode the byte.
			if ((q = base64_table_dec_8bit[*p.src.buf++]) >= 254) {
				st.eof = BASE64_EOF;
				// Treat character '=' as invalid for byte 1.
				break;
			}
			*p.dst.buf++ = st.carry | (q >> 4);
			st.carry = q << 4;
			st.bytes = 2;

			// Deliberate fallthrough.
			BASE64_FALLTHROUGH

		case 2:
			// Yield with success if there is no more input data.
			if (p.src.len-- == 0) {
				ret = 1;
				break;
			}

			// Fetch and decode the byte.
			if ((q = base64_table_dec_8bit[*p.src.buf++]) >= 254) {
				st.bytes = 3;
				// When q == 254, the input char is '='.
				// Check if next byte is also '=':
				if (q == 254) {
					if (p.src.len-- != 0) {
						st.bytes = 0;
						// EOF:
						st.eof = BASE64_EOF;
						q = base64_table_dec_8bit[*p.src.buf++];
						ret = ((q == 254) && (p.src.len == 0)) ? 1 : 0;
						break;
					}
					else {
						// Almost EOF
						st.eof = BASE64_AEOF;
						ret = 1;
						break;
					}
				}
				// If we get here, there was an error:
				break;
			}
			*p.dst.buf++ = st.carry | (q >> 2);
			st.carry = q << 6;
			st.bytes = 3;

			// Deliberate fallthrough.
			BASE64_FALLTHROUGH

		case 3:
			// Yield with success if there is no more input data.
			if (p.src.len-- == 0) {
				ret = 1;
				break;
			}

			// Fetch and decode the byte.
			if ((q = base64_table_dec_8bit[*p.src.buf++]) >= 254) {
				st.bytes = 0;
				st.eof = BASE64_EOF;
				// When q == 254, the input char is '='. Return 1 and EOF.
				// When q == 255, the input char is invalid. Return 0 and EOF.
				ret = ((q == 254) && (p.src.len == 0)) ? 1 : 0;
				break;
			}
			*p.dst.buf++ = st.carry | q;
			st.carry = 0;
			st.bytes = 0;
		}
	}

	// Update the state variables with the temporaries.
	state->eof = st.eof;
	state->bytes = st.bytes;
	state->carry = st.carry;

	// Calculate the number of bytes written to the destination buffer.
	*dst_len = p.dst.buf - (uint8_t *) dst;

	return ret;
}

// This function is used as a stub when a certain decoder is not compiled in.
// It discards the inputs and returns an invalid decoding result.
static inline int
stream_dec_stub (struct base64_state *state,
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
	return -1;
}
