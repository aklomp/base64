#include "../../codecs.h"
#include "config.h"
#include "../../env.h"
#include "../../stream_dec.h"
#include "../../stream_enc.h"

#if HAVE_SSE42
#  include <nmmintrin.h>

// Only enable inline assembly on supported compilers and on 64-bit CPUs.
#  ifndef BASE64_SSE42_USE_ASM
#    if (defined(__GNUC__) || defined(__clang__)) && BASE64_WORDSIZE == 64
#      define BASE64_SSE42_USE_ASM 1
#    else
#      define BASE64_SSE42_USE_ASM 0
#    endif
#  endif

#  include "../generic/32/dec_loop.h"
#  include "../generic/32/enc_loop.h"
#  include "../ssse3/dec_loop.h"

#  if BASE64_SSE42_USE_ASM
#    include "../ssse3/enc_loop_asm.h"
#  else
#    include "../ssse3/enc_loop.h"
#  endif

#endif

static void
stream_enc_sse42 (struct base64_state *state,
                  const char          *src,
                  size_t               src_len,
                  char                *dst,
                  size_t              *dst_len)
{
#if HAVE_SSE42
	stream_enc(state, src, src_len, dst, dst_len,
	           enc_loop_ssse3, enc_loop_generic_32);
#else
	stream_enc_stub(state, src, src_len, dst, dst_len);
#endif
}

static bool
stream_dec_sse42 (struct base64_state *state,
                  const char          *src,
                  size_t               src_len,
                  char                *dst,
                  size_t              *dst_len)
{
#if HAVE_SSE42
	return stream_dec(state, src, src_len, dst, dst_len,
	                  dec_loop_ssse3, dec_loop_generic_32);
#else
	return stream_dec_stub(state, src, src_len, dst, dst_len);
#endif
}

// Register the codec.
const struct base64_codec base64_codec_sse42 = {
	.dec = stream_dec_sse42,
	.enc = stream_enc_sse42,

#if HAVE_SSE42
	.avail = true,
#else
	.avail = false,
#endif
};
