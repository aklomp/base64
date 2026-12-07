#include "../../codecs.h"
#include "config.h"
#include "../../env.h"
#include "../../stream_dec.h"
#include "../../stream_enc.h"

#if HAVE_NEON64

// Only enable inline assembly on supported compilers.
#  if defined(__GNUC__) || defined(__clang__)
#    define BASE64_NEON64_USE_ASM
#  endif

#  include "../generic/32/dec_loop.h"
#  include "../generic/32/enc_loop.h"
#  include "dec_loop.h"

#  ifdef BASE64_NEON64_USE_ASM
#    include "enc_loop_asm.h"
#  else
#    include "enc_loop.h"
#  endif

#endif

static void
stream_enc_neon64 (struct base64_state *state,
                   const uint8_t       *src,
                   size_t               src_len,
                   uint8_t             *dst,
                   size_t              *dst_len)
{
#if HAVE_NEON64
	stream_enc(state, src, src_len, dst, dst_len,
	           enc_loop_neon64, enc_loop_generic_32);
#else
	stream_enc_stub(state, src, src_len, dst, dst_len);
#endif
}

static bool
stream_dec_neon64 (struct base64_state *state,
                   const uint8_t       *src,
                   size_t               src_len,
                   uint8_t             *dst,
                   size_t              *dst_len)
{
#if HAVE_NEON64
	return stream_dec(state, src, src_len, dst, dst_len,
	                  dec_loop_neon64, dec_loop_generic_32);
#else
	return stream_dec_stub(state, src, src_len, dst, dst_len);
#endif
}

// Register the codec.
const struct base64_codec base64_codec_neon64 = {
	.dec = stream_dec_neon64,
	.enc = stream_enc_neon64,

#if HAVE_NEON64
	.avail = true,
#else
	.avail = false,
#endif
};
