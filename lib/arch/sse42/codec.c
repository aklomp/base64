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
stream_enc_sse42 (struct akbase64_state *state,
                  const uint8_t         *src,
                  size_t                 src_len,
                  uint8_t              **dst)
{
#if HAVE_SSE42
	stream_enc(state, src, src_len, dst,
	           enc_loop_ssse3, enc_loop_generic_32);
#else
	stream_enc_stub(state, src, src_len, dst);
#endif
}

static bool
stream_dec_sse42 (struct akbase64_state *state,
                  const uint8_t         *src,
                  size_t                 src_len,
                  uint8_t              **dst)
{
#if HAVE_SSE42
	return stream_dec(state, src, src_len, dst,
	                  dec_loop_ssse3, dec_loop_generic_32);
#else
	return stream_dec_stub(state, src, src_len, dst);
#endif
}

// Function pointer structure.
static const struct akbase64_codec_fn fn = {
	.dec = stream_dec_sse42,
	.enc = stream_enc_sse42,
};

// Register the codec.
const struct akbase64_codec akbase64_codec_sse42 = {
	.name = "SSE42",
	.fn   = &fn,

#if HAVE_SSE42
	.avail = true,
#else
	.avail = false,
#endif
};
