#include <stdint.h>
#include <stddef.h>

#include "../include/libbase64.h"
#include "tables/tables.h"
#include "codecs.h"
#include "env.h"

// These static function pointers are initialized once when the library is
// first used, and remain in use for the remaining lifetime of the program.
// The idea being that CPU features don't change at runtime.
static const struct akbase64_codec *codec;

#ifdef _OPENMP

// Due to the overhead of initializing OpenMP and creating a pool of threads,
// we require the source buffer length to be larger than a threshold.
#  define OMP_THRESHOLD 20000

// Conditionally include OpenMP-accelerated codec implementations.
#  include "lib_openmp.h"
#endif

void
base64_stream_encode_init (struct akbase64_state *state, int flags)
{
	// If any of the arch force flags are set, redo the choice.
	if (codec == NULL || flags & BASE64_FLAGS_ARCH_MASK) {
		codec = akbase64_codec_choose(flags);
	}

	// The user can only set public flags, not internal ones.
	state->flags = flags & BASE64_FLAGS_ARCH_MASK;
	state->bytes = 0;
	state->carry = 0;
}

void
base64_stream_encode (struct akbase64_state *state,
                      const char            *src,
                      size_t                 srclen,
                      char                  *out,
                      size_t                *outlen)
{
	uint8_t *dst = (uint8_t *) out;
	const uint8_t *dst_orig = dst;

#ifdef _OPENMP
	if (srclen >= OMP_THRESHOLD) {
		stream_enc_openmp(state, (const uint8_t *) src, srclen, &dst);
	} else
#endif
	// Call the architecture-specific codec.
	codec->enc(state, (const uint8_t *) src, srclen, &dst);

	// Calculate the number of bytes written.
	*outlen = dst - dst_orig;
}

void
base64_stream_encode_final (struct akbase64_state *state,
                            char                  *out,
                            size_t                *outlen)
{
	uint8_t *o = (uint8_t *)out;

	if (state->bytes == 1) {
		*o++ = base64_table_enc_6bit[state->carry];
		*o++ = '=';
		*o++ = '=';
		*outlen = 3;
		return;
	}
	if (state->bytes == 2) {
		*o++ = base64_table_enc_6bit[state->carry];
		*o++ = '=';
		*outlen = 2;
		return;
	}
	*outlen = 0;
}

void
base64_stream_decode_init (struct akbase64_state *state, int flags)
{
	// If any of the arch force flags are set, redo the choice.
	if (codec == NULL || flags & BASE64_FLAGS_ARCH_MASK) {
		codec = akbase64_codec_choose(flags);
	}

	// The user can only set public flags, not internal ones.
	state->flags = flags & BASE64_FLAGS_ARCH_MASK;
	state->bytes = 0;
	state->carry = 0;
}

int
base64_stream_decode (struct akbase64_state *state,
                      const char            *src,
                      size_t                 srclen,
                      char                  *out,
                      size_t                *outlen)
{
	if (codec->avail == false) {
		*outlen = 0;
		return -1;
	}

	bool ret;
	uint8_t *dst = (uint8_t *) out;
	const uint8_t *dst_orig = dst;

#ifdef _OPENMP
	if (srclen >= OMP_THRESHOLD) {
		ret = stream_dec_openmp(state, (const uint8_t *) src, srclen, &dst);
	} else
#endif
	// Call the architecture-specific codec.
	ret = codec->dec(state, (const uint8_t *) src, srclen, &dst);

	// Calculate the number of bytes written.
	*outlen = dst - dst_orig;
	return ret ? 1 : 0;
}

void
base64_encode (const char *src,
               size_t      srclen,
               char       *out,
               size_t     *outlen,
               int         flags)
{
	size_t tail_len;
	struct akbase64_state state;

	// Initialize the stream state structure.
	base64_stream_encode_init(&state, flags);

	// Feed the whole source buffer to the stream encoder.
	base64_stream_encode(&state, src, srclen, out, outlen);

	// Finalize the stream by writing the remainder and padding characters.
	base64_stream_encode_final(&state, out + *outlen, &tail_len);

	// The final output length is the stream length plus the tail.
	*outlen += tail_len;
}

int
base64_decode (const char *src,
               size_t      srclen,
               char       *out,
               size_t     *outlen,
               int         flags)
{
	struct akbase64_state state;

	// Initialize the stream state structure.
	base64_stream_decode_init(&state, flags);

	// Feed the whole source buffer to the stream decoder.
	const int ret = base64_stream_decode(&state, src, srclen, out, outlen);

	// If the source buffer does not end on a quad boundary, the input data
	// was truncated and is considered invalid.
	if (ret && (state.bytes == 0)) {
		return ret;
	}

	return 0;
}
