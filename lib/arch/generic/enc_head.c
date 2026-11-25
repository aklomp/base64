// Use local temporaries to avoid cache thrashing:
struct base64_params p = {
	.state   = state,
	.src.buf = (const uint8_t *) src,
	.src.len = srclen,
	.dst.buf = (uint8_t *) out,
	.dst.len = 0,
};

struct base64_state st;
st.bytes = state->bytes;
st.carry = state->carry;

// Turn three bytes into four 6-bit numbers:
// in[0] = 00111111
// in[1] = 00112222
// in[2] = 00222233
// in[3] = 00333333

// Duff's device, a for() loop inside a switch() statement. Legal!
switch (st.bytes)
{
	for (;;)
	{
	case 0:
