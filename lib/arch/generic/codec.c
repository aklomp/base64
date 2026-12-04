#include <stdint.h>
#include <stddef.h>
#include <string.h>

#include "../../../include/libbase64.h"
#include "../../tables/tables.h"
#include "../../codecs.h"
#include "config.h"
#include "../../env.h"
#include "../../stream_dec.h"
#include "../../stream_enc.h"

#if BASE64_WORDSIZE == 32
#  include "32/enc_loop.c"
#elif BASE64_WORDSIZE == 64
#  include "64/enc_loop.c"
#endif

#if BASE64_WORDSIZE >= 32
#  include "32/dec_loop.c"
#endif

void
base64_stream_encode_plain (struct base64_state *state,
                            const char          *src,
                            size_t               src_len,
                            char                *dst,
                            size_t              *dst_len)
{
#if BASE64_WORDSIZE == 32
	stream_enc(state, src, src_len, dst, dst_len,
	           enc_loop_generic_32, NULL);
#elif BASE64_WORDSIZE == 64
	stream_enc(state, src, src_len, dst, dst_len,
	           enc_loop_generic_64, NULL);
#else
	stream_enc(state, src, src_len, dst, dst_len,
	           NULL, NULL);
#endif
}

int
base64_stream_decode_plain (struct base64_state *state,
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
