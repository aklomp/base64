		if (p.src.len-- == 0) {
			break;
		}
		*p.dst.buf++ = base64_table_enc_6bit[*p.src.buf >> 2];
		st.carry = (*p.src.buf++ << 4) & 0x30;
		st.bytes++;

		// Deliberate fallthrough:
		BASE64_FALLTHROUGH

	case 1:	if (p.src.len-- == 0) {
			break;
		}
		*p.dst.buf++ = base64_table_enc_6bit[st.carry | (*p.src.buf >> 4)];
		st.carry = (*p.src.buf++ << 2) & 0x3C;
		st.bytes++;

		// Deliberate fallthrough:
		BASE64_FALLTHROUGH

	case 2: if (p.src.len-- == 0) {
			break;
		}
		*p.dst.buf++ = base64_table_enc_6bit[st.carry | (*p.src.buf >> 6)];
		*p.dst.buf++ = base64_table_enc_6bit[*p.src.buf++ & 0x3F];
		st.bytes = 0;
	}
}

state->bytes = st.bytes;
state->carry = st.carry;

// Calculate the number of bytes written to the destination buffer.
*dst_len = p.dst.buf - (uint8_t *) dst;
