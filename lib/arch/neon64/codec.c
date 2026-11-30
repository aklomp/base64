#include <stdint.h>
#include <stddef.h>
#include <string.h>

#include "../../../include/libbase64.h"
#include "../../tables/tables.h"
#include "../../codecs.h"
#include "config.h"
#include "../../env.h"
#include "../generic/stream_dec.h"
#include "../generic/stream_enc.h"

#if HAVE_NEON64
#include <arm_neon.h>

// Only enable inline assembly on supported compilers.
#if defined(__GNUC__) || defined(__clang__)
#define BASE64_NEON64_USE_ASM
#endif

#include "../generic/32/dec_loop.c"
#include "../generic/32/enc_loop.c"
#include "dec_loop.c"

#ifdef BASE64_NEON64_USE_ASM
# include "enc_loop_asm.c"
#else
# include "enc_reshuffle.c"
# include "enc_loop.c"
#endif

#endif	// HAVE_NEON64

void
base64_stream_encode_neon64 (struct base64_state *state,
                             const char          *src,
                             size_t               src_len,
                             char                *dst,
                             size_t              *dst_len)
{
#if HAVE_NEON64
	stream_enc(state, src, src_len, dst, dst_len,
	           enc_loop_neon64, enc_loop_generic_32);
#else
	stream_enc_stub(state, src, src_len, dst, dst_len);
#endif
}

int
base64_stream_decode_neon64 (struct base64_state *state,
                             const char          *src,
                             size_t               src_len,
                             char                *dst,
                             size_t              *dst_len)
{
#if HAVE_NEON64
	return stream_dec(state, src, src_len, dst, dst_len,
	                  dec_loop_neon64, dec_loop_generic_32);
#else
	return stream_dec_stub(state, src, src_len, dst, dst_len);
#endif
}
