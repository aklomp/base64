#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

// Include the public header for `struct akbase64_state`.
#include "../include/libbase64.h"

// Internal flag definitions. These flags are set inside the `flags' member of
// the state structure, and are defined to not conflict with the public
// architecture force flags.

// Almost end-of-file: a padding character has been seen in byte 3 of an input
// quad, so byte 4 must also be a padding character.
#define AKBASE64_FLAG_ALMOST_EOF		(1 << 9)

// End-of-file: the end of the stream has been reached or invalid input has
// been encountered.
#define AKBASE64_FLAG_EOF			(1 << 10)

// Treat the occurrence of any padding characters as an error during decoding.
#define AKBASE64_FLAG_DEC_REJECT_PADDING	(1 << 11)

// Internal structure to group the parameters needed by encoding and decoding
// (codec) functions.
struct akbase64_params {

	// Reference to the immutable source buffer containing the data to
	// encode or decode.
	struct {

		// Pointer to the immutable source buffer, represented as plain
		// octets. This pointer is updated whenever source bytes are
		// consumed, so it always points to the next source byte.
		const uint8_t *buf;

		// Remaining length of the source buffer in bytes.
		size_t len;

	} src;

	// Reference to the destination buffer in which to place encoded or
	// decoded data.
	struct {

		// Pointer to the destination buffer, represented as plain
		// octets. This pointer is updated whenever destination bytes
		// are produced, so it always points to the next destination
		// byte.
		uint8_t *buf;

	} dst;
};

typedef void (* akbase64_enc_fn) (struct akbase64_state *, const uint8_t *, size_t, uint8_t **);
typedef bool (* akbase64_dec_fn) (struct akbase64_state *, const uint8_t *, size_t, uint8_t **);

// Internal structure to bundle a codec's decoder and encoder functions.
struct akbase64_codec {

	// Pointer to the codec's stream decoder function.
	akbase64_dec_fn dec;

	// Pointer to the codec's stream encoder function.
	akbase64_enc_fn enc;

	// Whether support for this codec has been compiled in.
	bool avail;
};

extern const struct akbase64_codec *akbase64_codec_choose (const int flags);
