#include "../../codecs.h"
#include "config.h"
#include "../../env.h"
#include "../../stream_dec.h"
#include "../../stream_enc.h"

#if HAVE_AVX512
#  include "../generic/32/dec_loop.h"
#  include "../generic/32/enc_loop.h"
#  include "../avx2/dec_loop.h"
#  include "enc_loop.h"
#endif

static void
stream_enc_avx512 (struct base64_state *state,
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

// Reuse AVX2 decoding. Not supporting AVX512 at present.
static bool
stream_dec_avx512 (struct base64_state *state,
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

// Register the codec.
const struct base64_codec base64_codec_avx512 = {
	.dec = stream_dec_avx512,
	.enc = stream_enc_avx512,

#if HAVE_AVX512
	.avail = true,
#else
	.avail = false,
#endif
};
