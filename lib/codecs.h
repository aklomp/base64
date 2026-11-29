#include "../include/libbase64.h"

// Internal structure to group the parameters needed by encoding and decoding
// (codec) functions.
struct base64_params {

	// Pointer to the codec state structure.
	struct base64_state *state;

	// Reference to the immutable source buffer containing the data to
	// encode or decode.
	struct {

		// Pointer to the immutable source buffer, represented as plain
		// octets. This pointer is updated whenever source bytes are
		// consumed, so it always points to the next source byte.
		const uint8_t *buf;

		// Remaining length of the source buffer in bytes.
		size_t len;

	} src;

	// Reference to the destination buffer in which to place encoded or
	// decoded data.
	struct {

		// Pointer to the destination buffer, represented as plain
		// octets. This pointer is updated whenever destination bytes
		// are produced, so it always points to the next destination
		// byte.
		uint8_t *buf;

	} dst;
};

// This function is used as a stub when a certain encoder is not compiled in.
// It discards the inputs and returns zero output bytes.
static inline void
base64_enc_stub (struct base64_state *state,
                 const char          *src,
                 size_t               src_len,
                 char                *dst,
                 size_t              *dst_len)
{
	(void) state;
	(void) src;
	(void) src_len;
	(void) dst;

	*dst_len = 0;
}

// This function is used as a stub when a certain decoder is not compiled in.
// It discards the inputs and returns an invalid decoding result.
static inline int
base64_dec_stub (struct base64_state *state,
                 const char          *src,
                 size_t               src_len,
                 char                *dst,
                 size_t              *dst_len)
{
	(void) state;
	(void) src;
	(void) src_len;
	(void) dst;
	(void) dst_len;

	return -1;
}

typedef void (* base64_enc_fn) (struct base64_state *, const char *, size_t, char *, size_t *);
typedef int  (* base64_dec_fn) (struct base64_state *, const char *, size_t, char *, size_t *);

struct codec
{
	base64_enc_fn enc;
	base64_dec_fn dec;
};

extern void codec_choose (struct codec *, int flags);
