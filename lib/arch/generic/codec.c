#include "../../codecs.h"
#include "../../env.h"
#include "../../stream_dec.h"
#include "../../stream_enc.h"

#if BASE64_WORDSIZE == 64
#  include "64/enc_loop.h"
#elif BASE64_WORDSIZE == 32
#  include "32/enc_loop.h"
#endif

#if BASE64_WORDSIZE >= 32
#  include "32/dec_loop.h"
#endif

static void
stream_enc_plain (struct base64_state *state,
                  const char          *src,
                  size_t               src_len,
                  char                *dst,
                  size_t              *dst_len)
{
#if BASE64_WORDSIZE == 64
	stream_enc(state, src, src_len, dst, dst_len,
	           enc_loop_generic_64, NULL);
#elif BASE64_WORDSIZE == 32
	stream_enc(state, src, src_len, dst, dst_len,
	           enc_loop_generic_32, NULL);
#else
	stream_enc(state, src, src_len, dst, dst_len,
	           NULL, NULL);
#endif
}

static bool
stream_dec_plain (struct base64_state *state,
                  const char          *src,
                  size_t               src_len,
                  char                *dst,
                  size_t              *dst_len)
{
#if BASE64_WORDSIZE >= 32
	return stream_dec(state, src, src_len, dst, dst_len,
	                  dec_loop_generic_32, NULL);
#else
	return stream_dec(state, src, src_len, dst, dst_len,
	                  NULL, NULL);
#endif
}

// Register the codec.
const struct base64_codec base64_codec_plain = {
	.dec   = stream_dec_plain,
	.enc   = stream_enc_plain,
	.avail = true,
};
