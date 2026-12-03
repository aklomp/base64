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
akbase64_stream_encode_init (struct akbase64_state *state, int flags)
{
	// If any of the arch force flags are set, redo the choice.
	if (codec == NULL || flags & AKBASE64_FLAGS_ARCH_MASK) {
		codec = akbase64_codec_choose(flags);
	}

	// The user can only set public flags, not internal ones.
	state->flags = flags & AKBASE64_FLAGS_ARCH_MASK;
	state->bytes = 0;
	state->carry = 0;
}

void
akbase64_stream_encode (struct akbase64_state *state,
                        const void            *src,
                        size_t                 src_len,
                        void                  *dst,
                        size_t                *dst_len)
{
	uint8_t *dst_new = dst;

#ifdef _OPENMP
	if (src_len >= OMP_THRESHOLD) {
		stream_enc_openmp(state, src, src_len, &dst_new);
	} else
#endif
	// Call the architecture-specific codec.
	codec->fn->enc(state, src, src_len, &dst_new);

	// Calculate the number of bytes written.
	*dst_len = dst_new - (uint8_t *) dst;
}

void
akbase64_stream_encode_final (struct akbase64_state *state,
                              void                  *dst,
                              size_t                *dst_len)
{
	uint8_t *d = dst;

	switch (state->bytes) {
	case 1:
		*d++ = base64_table_enc_6bit[state->carry];
		*d++ = '=';
		*d++ = '=';
		*dst_len = 3;
		break;

	case 2:
		*d++ = base64_table_enc_6bit[state->carry];
		*d++ = '=';
		*dst_len = 2;
		break;

	default:
		*dst_len = 0;
		break;
	}
}

void
akbase64_stream_decode_init (struct akbase64_state *state, int flags)
{
	// If any of the arch force flags are set, redo the choice.
	if (codec == NULL || flags & AKBASE64_FLAGS_ARCH_MASK) {
		codec = akbase64_codec_choose(flags);
	}

	// The user can only set public flags, not internal ones.
	state->flags = flags & AKBASE64_FLAGS_ARCH_MASK;
	state->bytes = 0;
	state->carry = 0;
}

int
akbase64_stream_decode (struct akbase64_state *state,
                        const void            *src,
                        size_t                 src_len,
                        void                  *dst,
                        size_t                *dst_len)
{
	if (codec->avail == false) {
		*dst_len = 0;
		return -1;
	}

	bool ret;
	uint8_t *dst_new = dst;

#ifdef _OPENMP
	if (src_len >= OMP_THRESHOLD) {
		ret = stream_dec_openmp(state, src, src_len, &dst_new);
	} else
#endif
	// Call the architecture-specific codec.
	ret = codec->fn->dec(state, src, src_len, &dst_new);

	// Calculate the number of bytes written.
	*dst_len = dst_new - (uint8_t *) dst;
	return ret ? 1 : 0;
}

void
akbase64_encode (const void *src,
                 size_t      src_len,
                 void       *dst,
                 size_t     *dst_len,
                 int         flags)
{
	size_t tail_len;
	struct akbase64_state state;

	// Initialize the stream state structure.
	akbase64_stream_encode_init(&state, flags);

	// Feed the whole source buffer to the stream encoder.
	akbase64_stream_encode(&state, src, src_len, dst, dst_len);

	// Finalize the stream by writing the remainder and padding characters.
	akbase64_stream_encode_final(&state, (uint8_t *) dst + *dst_len, &tail_len);

	// The final output length is the stream length plus the tail.
	*dst_len += tail_len;
}

int
akbase64_decode (const void *src,
                 size_t      src_len,
                 void       *dst,
                 size_t     *dst_len,
                 int         flags)
{
	struct akbase64_state state;

	// Initialize the stream state structure.
	akbase64_stream_decode_init(&state, flags);

	// Feed the whole source buffer to the stream decoder.
	const int ret = akbase64_stream_decode(&state, src, src_len, dst, dst_len);

	// If the source buffer does not end on a quad boundary, the input data
	// was truncated and is considered invalid.
	if (ret && (state.bytes == 0)) {
		return ret;
	}

	return 0;
}
