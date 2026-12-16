#ifndef AKBASE64_COMPAT_H
#define AKBASE64_COMPAT_H

// This header file is a compatibility shim that converts calls to the old
// `base64` API to the new `akbase64` API. Its goal is to ease migration for
// users of the old API. New users should never use this. They should only use
// the new API, which is more featureful and supported.
//
// The emulation layer is essentially transparent but not perfect. The biggest
// difference is that the old library did runtime feature detection once and
// stored the result internally for future use. The new API is stateless, and
// does runtime feature detection for each call unless one of the force flags
// is given. If this is undesirable, please convert to the new API.

#include "libbase64.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BASE64_FORCE_AVX2      (1 << 0)
#define BASE64_FORCE_NEON32    (1 << 1)
#define BASE64_FORCE_NEON64    (1 << 2)
#define BASE64_FORCE_PLAIN     (1 << 3)
#define BASE64_FORCE_SSSE3     (1 << 4)
#define BASE64_FORCE_SSE41     (1 << 5)
#define BASE64_FORCE_SSE42     (1 << 6)
#define BASE64_FORCE_AVX       (1 << 7)
#define BASE64_FORCE_AVX512    (1 << 8)

#define BASE64_FLAGS_ARCH_MASK ((1 << 9) - 1)

// The old state structure is just a wrapper around the new one.
struct base64_state {
	struct akbase64_state state;
};

// Convert the old "force flags" to codec object pointers.
static inline const struct akbase64_codec *
akbase64_flags_to_codec (const int flags)
{
	static const struct akbase64_codec *map[] = {
		&akbase64_codec_avx2,
		&akbase64_codec_neon32,
		&akbase64_codec_neon64,
		&akbase64_codec_plain,
		&akbase64_codec_ssse3,
		&akbase64_codec_sse41,
		&akbase64_codec_sse42,
		&akbase64_codec_avx,
		&akbase64_codec_avx512,
	};

	if ((flags & BASE64_FLAGS_ARCH_MASK) == 0) {
		return NULL;
	}

	for (int i = 0; i < 9; i++) {
		if (flags & (1 << i)) {
			return map[i];
		}
	}

	return NULL;
}

// Initialize the state structure for stream decoding.
static inline void
base64_stream_decode_init (struct base64_state *state, int flags)
{
	const struct akbase64_codec *codec = akbase64_flags_to_codec(flags);

	akbase64_stream_decode_init(&state->state, codec);
}

// Decode a chunk of data within a stream.
static inline int
base64_stream_decode (struct base64_state *state,
                      const char          *src,
                      size_t               src_len,
                      char                *dst,
                      size_t              *dst_len)
{
	if (state->state.codec->avail == false) {
		return -1;
	}

	return akbase64_stream_decode(&state->state, src, src_len, dst, dst_len);
}

// Initialize the state structure for stream encoding.
static inline void
base64_stream_encode_init (struct base64_state *state, int flags)
{
	const struct akbase64_codec *codec = akbase64_flags_to_codec(flags);

	akbase64_stream_encode_init(&state->state, codec);
}

// Encode a chunk of data within a stream.
static inline void
base64_stream_encode (struct base64_state *state,
                      const char          *src,
                      size_t               src_len,
                      char                *dst,
                      size_t              *dst_len)
{
	akbase64_stream_encode(&state->state, src, src_len, dst, dst_len);
}

// Add final padding characters to an encoded stream.
static inline void
base64_stream_encode_final (struct base64_state *state,
                            char                *dst,
                            size_t              *dst_len)
{
	akbase64_stream_encode_final(&state->state, dst, dst_len);
}

// One-shot decoding.
static inline int
base64_decode (const char *src,
               size_t      src_len,
               char       *dst,
               size_t     *dst_len,
               int         flags)
{
	const struct akbase64_codec *codec = akbase64_flags_to_codec(flags);

	return akbase64_decode(codec, src, src_len, dst, dst_len);
}

// One-shot encoding.
static inline void
base64_encode (const char *src,
               size_t      src_len,
               char       *dst,
               size_t     *dst_len,
               int         flags)
{
	const struct akbase64_codec *codec = akbase64_flags_to_codec(flags);

	akbase64_encode(codec, src, src_len, dst, dst_len);
}

#ifdef __cplusplus
}
#endif

#endif // AKBASE64_COMPAT_H
