#include "../../codecs.h"
#include "config.h"
#include "../../env.h"
#include "../../stream_dec.h"
#include "../../stream_enc.h"

#if HAVE_SSSE3

// Only enable inline assembly on supported compilers and on 64-bit CPUs.
// 32-bit CPUs with SSSE3 support, such as low-end Atoms, only have eight XMM
// registers, which is not enough to run the inline assembly.
#  ifndef BASE64_SSSE3_USE_ASM
#    if (defined(__GNUC__) || defined(__clang__)) && BASE64_WORDSIZE == 64
#      define BASE64_SSSE3_USE_ASM 1
#    else
#      define BASE64_SSSE3_USE_ASM 0
#    endif
#  endif

#  include "../generic/32/dec_loop.h"
#  include "../generic/32/enc_loop.h"
#  include "dec_loop.h"

#  if BASE64_SSSE3_USE_ASM
#    include "enc_loop_asm.h"
#  else
#    include "enc_loop.h"
#  endif

#endif

static void
stream_enc_ssse3 (struct base64_state *state,
                  const char          *src,
                  size_t               src_len,
                  char                *dst,
                  size_t              *dst_len)
{
#if HAVE_SSSE3
	stream_enc(state, src, src_len, dst, dst_len,
	           enc_loop_ssse3, enc_loop_generic_32);
#else
	stream_enc_stub(state, src, src_len, dst, dst_len);
#endif
}

static bool
stream_dec_ssse3 (struct base64_state *state,
                  const char          *src,
                  size_t               src_len,
                  char                *dst,
                  size_t              *dst_len)
{
#if HAVE_SSSE3
	return stream_dec(state, src, src_len, dst, dst_len,
	                  dec_loop_ssse3, dec_loop_generic_32);
#else
	return stream_dec_stub(state, src, src_len, dst, dst_len);
#endif
}

// Register the codec.
const struct base64_codec base64_codec_ssse3 = {
	.dec = stream_dec_ssse3,
	.enc = stream_enc_ssse3,

#if HAVE_SSSE3
	.avail = true,
#else
	.avail = false,
#endif
};
