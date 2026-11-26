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

#if HAVE_AVX
#include <immintrin.h>

// Only enable inline assembly on supported compilers and on 64-bit CPUs.
#ifndef BASE64_AVX_USE_ASM
# if (defined(__GNUC__) || defined(__clang__)) && BASE64_WORDSIZE == 64
#  define BASE64_AVX_USE_ASM 1
# else
#  define BASE64_AVX_USE_ASM 0
# endif
#endif

#include "../generic/32/dec_loop.c"
#include "../generic/32/enc_loop.c"
#include "../ssse3/dec_reshuffle.c"
#include "../ssse3/dec_loop.c"

#if BASE64_AVX_USE_ASM
# include "enc_loop_asm.c"
#else
# include "../ssse3/enc_translate.c"
# include "../ssse3/enc_reshuffle.c"
# include "../ssse3/enc_loop.c"
#endif

#endif	// HAVE_AVX

void
base64_stream_encode_avx (struct base64_state *state,
                          const char          *src,
                          size_t               src_len,
                          char                *dst,
                          size_t              *dst_len)
{
#if HAVE_AVX

	// For supported compilers, use a hand-optimized inline assembly
	// encoder. Otherwise fall back on the SSSE3 encoder, but compiled with
	// AVX flags to generate better optimized AVX code.

# if BASE64_AVX_USE_ASM
	stream_enc(state, src, src_len, dst, dst_len,
	           enc_loop_avx, enc_loop_generic_32);
# else
	stream_enc(state, src, src_len, dst, dst_len,
	           enc_loop_ssse3, enc_loop_generic_32);
# endif
#else
	stream_enc_stub(state, src, src_len, dst, dst_len);
#endif
}

int
base64_stream_decode_avx (struct base64_state *state,
                          const char          *src,
                          size_t               src_len,
                          char                *dst,
                          size_t              *dst_len)
{
#if HAVE_AVX
	return stream_dec(state, src, src_len, dst, dst_len,
	                  dec_loop_ssse3, dec_loop_generic_32);
#else
	return stream_dec_stub(state, src, src_len, dst, dst_len);
#endif
}
