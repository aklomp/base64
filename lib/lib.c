#include <stdint.h>
#include <stddef.h>

#include "../include/libbase64.h"
#include "tables/tables.h"
#include "codecs.h"
#include "env.h"

// Due to the overhead of initializing OpenMP and creating a pool of threads,
// we require the source buffer length to be larger than a threshold.
#define OMP_THRESHOLD 20000

// Public codec table.
const struct akbase64_codec *akbase64_codec_table[] = {
	[AKBASE64_ARCH_PLAIN]  = &akbase64_codec_plain,
	[AKBASE64_ARCH_AVX]    = &akbase64_codec_avx,
	[AKBASE64_ARCH_AVX2]   = &akbase64_codec_avx2,
	[AKBASE64_ARCH_AVX512] = &akbase64_codec_avx512,
	[AKBASE64_ARCH_NEON32] = &akbase64_codec_neon32,
	[AKBASE64_ARCH_NEON64] = &akbase64_codec_neon64,
	[AKBASE64_ARCH_SSE41]  = &akbase64_codec_sse41,
	[AKBASE64_ARCH_SSE42]  = &akbase64_codec_sse42,
	[AKBASE64_ARCH_SSSE3]  = &akbase64_codec_ssse3,
};

// These static function pointers are initialized once when the library is
// first used, and remain in use for the remaining lifetime of the program.
// The idea being that CPU features don't change at runtime.
static const struct akbase64_codec *codec;

#ifdef _OPENMP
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
	state->codec = codec;
	state->openmp_threshold = OMP_THRESHOLD;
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
	if (src_len >= state->openmp_threshold) {
		stream_enc_openmp(state, src, src_len, &dst_new);
	} else
#endif
	// Call the architecture-specific codec.
	state->codec->fn->enc(state, src, src_len, &dst_new);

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
	state->codec = codec;
	state->openmp_threshold = OMP_THRESHOLD;
}

int
akbase64_stream_decode (struct akbase64_state *state,
                        const void            *src,
                        size_t                 src_len,
                        void                  *dst,
                        size_t                *dst_len)
{
	if (state->codec->avail == false) {
		*dst_len = 0;
		return -1;
	}

	bool ret;
	uint8_t *dst_new = dst;

#ifdef _OPENMP
	if (src_len >= state->openmp_threshold) {
		ret = stream_dec_openmp(state, src, src_len, &dst_new);
	} else
#endif
	// Call the architecture-specific codec.
	ret = state->codec->fn->dec(state, src, src_len, &dst_new);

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
