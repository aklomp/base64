#include "../../codecs.h"
#include "config.h"
#include "../../env.h"
#include "../../stream_dec.h"
#include "../../stream_enc.h"

#ifdef __arm__
#  if (defined(__ARM_NEON__) || defined(__ARM_NEON)) && HAVE_NEON32
#    define BASE64_USE_NEON32
#  endif
#endif

#ifdef BASE64_USE_NEON32
#  include <arm_neon.h>

// Only enable inline assembly on supported compilers.
#  if defined(__GNUC__) || defined(__clang__)
#    define BASE64_NEON32_USE_ASM
#  endif

static BASE64_FORCE_INLINE uint8x16_t
vqtbl1q_u8 (const uint8x16_t lut, const uint8x16_t indices)
{
	// NEON32 only supports 64-bit wide lookups in 128-bit tables. Emulate
	// the NEON64 `vqtbl1q_u8` intrinsic to do 128-bit wide lookups.
	uint8x8x2_t lut2;
	uint8x8x2_t result;

	lut2.val[0] = vget_low_u8(lut);
	lut2.val[1] = vget_high_u8(lut);

	result.val[0] = vtbl2_u8(lut2, vget_low_u8(indices));
	result.val[1] = vtbl2_u8(lut2, vget_high_u8(indices));

	return vcombine_u8(result.val[0], result.val[1]);
}

#  include "../generic/32/dec_loop.h"
#  include "../generic/32/enc_loop.h"
#  include "dec_loop.h"
#  include "enc_loop.h"

#endif

static void
stream_enc_neon32 (struct base64_state *state,
                   const uint8_t       *src,
                   size_t               src_len,
                   uint8_t             *dst,
                   size_t              *dst_len)
{
#ifdef BASE64_USE_NEON32
	stream_enc(state, src, src_len, dst, dst_len,
	           enc_loop_neon32, enc_loop_generic_32);
#else
	stream_enc_stub(state, src, src_len, dst, dst_len);
#endif
}

static bool
stream_dec_neon32 (struct base64_state *state,
                   const uint8_t       *src,
                   size_t               src_len,
                   uint8_t             *dst,
                   size_t              *dst_len)
{
#ifdef BASE64_USE_NEON32
	return stream_dec(state, src, src_len, dst, dst_len,
	                  dec_loop_neon32, dec_loop_generic_32);
#else
	return stream_dec_stub(state, src, src_len, dst, dst_len);
#endif
}

// Register the codec.
const struct base64_codec base64_codec_neon32 = {
	.dec = stream_dec_neon32,
	.enc = stream_enc_neon32,

#ifdef BASE64_USE_NEON32
	.avail = true,
#else
	.avail = false,
#endif
};
