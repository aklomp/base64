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

#if HAVE_AVX512
#include <immintrin.h>

#include "../generic/32/dec_loop.c"
#include "../generic/32/enc_loop.c"
#include "../avx2/dec_reshuffle.c"
#include "../avx2/dec_loop.c"
#include "enc_reshuffle_translate.c"
#include "enc_loop.c"

#endif	// HAVE_AVX512

void
base64_stream_encode_avx512 (struct base64_state *state,
                             const char          *src,
                             size_t               src_len,
                             char                *dst,
                             size_t              *dst_len)
{
#if HAVE_AVX512
	stream_enc(state, src, src_len, dst, dst_len,
	           enc_loop_avx512, enc_loop_generic_32);
#else
	stream_enc_stub(state, src, src_len, dst, dst_len);
#endif
}

// Reuse AVX2 decoding. Not supporting AVX512 at present
int
base64_stream_decode_avx512 (struct base64_state *state,
                             const char          *src,
                             size_t               src_len,
                             char                *dst,
                             size_t              *dst_len)
{
#if HAVE_AVX512
	return stream_dec(state, src, src_len, dst, dst_len,
	                  dec_loop_avx2, dec_loop_generic_32);
#else
	return stream_dec_stub(state, src, src_len, dst, dst_len);
#endif
}
