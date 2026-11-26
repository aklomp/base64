#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>

#include "../../../include/libbase64.h"
#include "../../tables/tables.h"
#include "../../codecs.h"
#include "config.h"
#include "../../env.h"
#include "../generic/stream_dec.h"
#include "../generic/stream_enc.h"

#if HAVE_AVX2
#include <immintrin.h>

// Only enable inline assembly on supported compilers and on 64-bit CPUs.
#ifndef BASE64_AVX2_USE_ASM
# if (defined(__GNUC__) || defined(__clang__)) && BASE64_WORDSIZE == 64
#  define BASE64_AVX2_USE_ASM 1
# else
#  define BASE64_AVX2_USE_ASM 0
# endif
#endif

#include "../generic/32/dec_loop.c"
#include "../generic/32/enc_loop.c"
#include "dec_reshuffle.c"
#include "dec_loop.c"

#if BASE64_AVX2_USE_ASM
# include "enc_loop_asm.c"
#else
# include "enc_translate.c"
# include "enc_reshuffle.c"
# include "enc_loop.c"
#endif

#endif	// HAVE_AVX2

void
base64_stream_encode_avx2 (struct base64_state *state,
                           const char          *src,
                           size_t               src_len,
                           char                *dst,
                           size_t              *dst_len)
{
#if HAVE_AVX2
	stream_enc(state, src, src_len, dst, dst_len,
	           enc_loop_avx2, enc_loop_generic_32);
#else
	stream_enc_stub(state, src, src_len, dst, dst_len);
#endif
}

int
base64_stream_decode_avx2 (struct base64_state *state,
                           const char          *src,
                           size_t               src_len,
                           char                *dst,
                           size_t              *dst_len)
{
#if HAVE_AVX2
	return stream_dec(state, src, src_len, dst, dst_len,
	                  dec_loop_avx2, dec_loop_generic_32);
#else
	return stream_dec_stub(state, src, src_len, dst, dst_len);
#endif
}
