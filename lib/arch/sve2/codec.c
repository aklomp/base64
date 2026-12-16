#include "../../codecs.h"
#include "config.h"
#include "../../env.h"
#include "../../stream_dec.h"
#include "../../stream_enc.h"

#if HAVE_SVE2
#  include "../generic/32/dec_loop.h"
#  include "../generic/32/enc_loop.h"
#  include "dec_loop.h"
#  include "enc_loop.h"
#endif

static void
stream_enc_sve2 (struct base64_state *state,
                 const uint8_t       *src,
                 size_t               src_len,
                 uint8_t            **dst)
{
#if HAVE_SVE2
	stream_enc(state, src, src_len, dst,
	           enc_loop_sve2, enc_loop_generic_32);
#else
	stream_enc_stub(state, src, src_len, dst);
#endif
}

static bool
stream_dec_sve2 (struct base64_state *state,
                 const uint8_t       *src,
                 size_t               src_len,
                 uint8_t            **dst)
{
#if HAVE_SVE2
	return stream_dec(state, src, src_len, dst,
	                  dec_loop_sve2, dec_loop_generic_32);
#else
	return stream_dec_stub(state, src, src_len, dst);
#endif
}

// Register the codec.
const struct base64_codec base64_codec_sve2 = {
	.dec = stream_dec_sve2,
	.enc = stream_enc_sve2,

#if HAVE_SVE2
	.avail = true,
#else
	.avail = false,
#endif
};
