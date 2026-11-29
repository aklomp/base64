#include <stdint.h>
#include <stddef.h>
#include <string.h>

#include "../../../include/libbase64.h"
#include "../../tables/tables.h"
#include "../../codecs.h"
#include "config.h"
#include "../../env.h"
#include "../generic/stream_enc.h"

#ifdef __arm__
#  if (defined(__ARM_NEON__) || defined(__ARM_NEON)) && HAVE_NEON32
#    define BASE64_USE_NEON32
#  endif
#endif

#ifdef BASE64_USE_NEON32
#include <arm_neon.h>

// Only enable inline assembly on supported compilers.
#if defined(__GNUC__) || defined(__clang__)
#define BASE64_NEON32_USE_ASM
#endif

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

#include "../generic/32/dec_loop.c"
#include "../generic/32/enc_loop.c"
#include "dec_loop.c"
#include "enc_reshuffle.c"
#include "enc_translate.c"
#include "enc_loop.c"

#endif	// BASE64_USE_NEON32

void
base64_stream_encode_neon32 (struct base64_state *state,
                             const char          *src,
                             size_t               src_len,
                             char                *dst,
                             size_t              *dst_len)
{
#ifdef BASE64_USE_NEON32

	// Stride size is so large on these NEON 32-bit functions (48 bytes
	// encode, 32 bytes decode) that we inline the uint32 codec to stay
	// performant on smaller inputs.
	stream_enc(state, src, src_len, dst, dst_len,
	           enc_loop_neon32, enc_loop_generic_32);
#else
	stream_enc_stub(state, src, src_len, dst, dst_len);
#endif
}

int
base64_stream_decode_neon32 (struct base64_state *state,
                             const char          *src,
                             size_t               src_len,
                             char                *dst,
                             size_t              *dst_len)
{
#ifdef BASE64_USE_NEON32
	#include "../generic/dec_head.c"
	dec_loop_neon32(&p);
	dec_loop_generic_32(&p);
	#include "../generic/dec_tail.c"
#else
	return base64_dec_stub(state, src, src_len, dst, dst_len);
#endif
}
