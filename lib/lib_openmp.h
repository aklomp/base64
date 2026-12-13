#pragma once

#include <stddef.h>
#include <omp.h>

// This code makes some assumptions on the implementation of
// base64_stream_encode_init(), base64_stream_encode() and base64_stream_decode().
// Basically these assumptions boil down to that when breaking the src into
// parts, out parts can be written without side effects.
// This is met when:
// 1) base64_stream_encode() and base64_stream_decode() don't use globals;
// 2) the shared buffers src and dst are not read or written outside of the
//    bounds of their parts, i.e.  when base64_stream_encode() reads a multiple
//    of 3 bytes, it must write no more then a multiple of 4 bytes, not even
//    temporarily;
// 3) the state flag can be discarded after base64_stream_encode() and
//    base64_stream_decode() on the parts.

static int
dec_openmp (const char *src,
            size_t      src_len,
            char       *dst,
            size_t     *dst_len,
            int         flags)
{
	int num_threads, result = 0;
	size_t last_len;
	size_t slice_len_src, slice_len_dst;
	struct base64_state state;

	// Request a number of threads but not necessarily get them.
	#pragma omp parallel
	{
		// Get the number of threads used from one thread only,
		// as num_threads is a shared var.
		#pragma omp single
		{
			num_threads = omp_get_num_threads();

			// Split the input string into num_threads parts, each
			// part a multiple of 4 bytes (a quad). Leave at least
			// four bytes of input in the source buffer, so that
			// the tail, including any padding characters, is
			// handled by a single-threaded cleanup pass.
			const size_t slice_quads = (src_len - 4) / (num_threads * 4);

			// Each input quad generates 3 bytes of output.
			slice_len_src = slice_quads * 4;
			slice_len_dst = slice_quads * 3;

			// Length of the remaining source bytes, which are
			// handled by a single-threaded cleanup pass.
			last_len = src_len - num_threads * slice_len_src;

			// Initialize the stream reader.
			base64_stream_decode_init(&state, flags);

			// Set the "reject padding" flag inside the state
			// structure to ensure that the decoding threads reject
			// any padding characters in their buffer slice.
			// Padding characters will be handled at the end by a
			// single-threaded cleanup pass.
			state.flags |= BASE64_FLAG_DEC_REJECT_PADDING;
		}

		// Single has an implicit barrier for all threads to wait here
		// for the above to complete. Each thread gets a private copy
		// of the initialized state structure.
		#pragma omp for firstprivate(state) reduction(+:result) schedule(static,1)
		for (int i = 0; i < num_threads; i++) {
			const char *slice_src = src + i * slice_len_src;
			char       *slice_dst = dst + i * slice_len_dst;
			size_t      unused;

			// Feed each input slice to the stream reader. The
			// number of bytes written to the destination buffer is
			// a known fixed amount, so the dst length is ignored.
			result = base64_stream_decode(&state, slice_src, slice_len_src, slice_dst, &unused);
		}
	}

	// If `result' equals `-num_threads', then all threads returned -1,
	// indicating that the requested codec is not available.
	if (result == -num_threads) {
		return -1;
	}

	// If `result' does not equal `num_threads', then at least one of the
	// threads hit a decode error.
	if (result != num_threads) {
		return 0;
	}

	// Construct pointers to the remaining part of the buffers.
	const char *last_src = src + num_threads * slice_len_src;
	char       *last_dst = dst + num_threads * slice_len_dst;

	// The initial state can be reused because each thread ended on a quad
	// boundary. Clear the flag to allow padding characters in the input.
	state.flags &= ~BASE64_FLAG_DEC_REJECT_PADDING;

	// Decode the remaining bytes.
	if (!base64_stream_decode(&state, last_src, last_len, last_dst, &last_len)) {
		return 0;
	}

	// If the source buffer does not end on a quad boundary, the input data
	// was truncated and is considered invalid.
	if (state.bytes != 0) {
		return 0;
	}

	// The final output length is the stream length plus the tail.
	*dst_len = (last_dst - dst) + last_len;
	return 1;
}

/// Decode a section of Base64 input, using the state variable to restart the
/// decoder state machine from where the last call stopped. Accelerate the
/// decoding by parallellizing it over multiple threads with OpenMP.
///
/// This function should generally only be called with buffers larger than a
/// given threshold, because there is a significant startup cost to setting up
/// the OpenMP threads. However, to make testing easier, this function accepts
/// buffers of all lengths.
///
/// \param[in,out] state   Valid pointer to the decoder's state structure.
/// \param[in]     src     Valid pointer to the source buffer.
/// \param[in]     src_len Length of the source buffer in bytes.
/// \param[in,out] dst     Valid pointer to the pointer to the destination
///                        buffer. The pointer to the destination buffer (owned
///                        by the caller) will be updated to point to the next
///                        free byte after decoding, so that the caller can
///                        calculate the number of bytes written.
///
/// \retval true  Section successfully decoded.
/// \retval false A decoding error occurred.
static bool
stream_dec_openmp (struct base64_state *state,
                   const uint8_t       *src,
                   size_t               src_len,
                   uint8_t            **dst)
{
	bool result = true;
	int num_threads;
	size_t slice_len_src;
	size_t slice_len_dst;

	// If the decoding state is not on the first byte of an input quad,
	// then first try to decode up to the next quad boundary.
	if (state->bytes != 0) {

		// Number of bytes to process until the input is aligned.
		const size_t align = 4 - state->bytes;

		// Take a shortcut if the source buffer is too small to align.
		if (src_len < align) {
			return codec->dec(state, src, src_len, dst);
		}

		// Align the input to the next quad boundary.
		if (codec->dec(state, src, align, dst) == false) {
			return false;
		}
		src     += align;
		src_len -= align;
	}

	// Must have at least four source bytes to enter the parallel block.
	if (src_len < 4) {
		return codec->dec(state, src, src_len, dst);
	}

	// Request a number of threads but not necessarily get them.
	#pragma omp parallel
	{
		// Get the number of threads used from one thread only,
		// as num_threads is a shared var.
		#pragma omp single
		{
			num_threads = omp_get_num_threads();

			// Split the input string into num_threads parts, each
			// part a multiple of 4 bytes (a quad). Leave at least
			// four bytes of input in the source buffer, so that
			// the tail, including any padding characters, is
			// handled by a single-threaded cleanup pass.
			const size_t slice_quads = (src_len - 4) / (num_threads * 4);

			// Each input quad generates 3 bytes of output.
			slice_len_src = slice_quads * 4;
			slice_len_dst = slice_quads * 3;

			// Set the "reject padding" flag inside the state
			// structure to ensure that the decoding threads reject
			// any padding characters in their buffer slice.
			// Padding characters will be handled at the end by a
			// single-threaded cleanup pass.
			state->flags |= BASE64_FLAG_DEC_REJECT_PADDING;
		}

		// Single has an implicit barrier for all threads to wait here
		// for the above to complete. Each thread gets a private copy
		// of the initialized state structure.
		#pragma omp for firstprivate(state) reduction(&:result) schedule(static,1)
		for (int i = 0; i < num_threads; i++) {
			const uint8_t *slice_src =  src + i * slice_len_src;
			uint8_t       *slice_dst = *dst + i * slice_len_dst;

			// Feed each input slice to the stream decoder.
			result = codec->dec(state, slice_src, slice_len_src, &slice_dst);
		}
	}

	// If `result' is false, then at least one of the threads hit a
	// decoding error.
	if (result == false) {
		return false;
	}

	// Consume the thread slices from the source buffer.
	src     += num_threads * slice_len_src;
	src_len -= num_threads * slice_len_src;

	// Add the thread slices to the destination buffer.
	*dst += num_threads * slice_len_dst;

	// The initial state can be reused because each thread ended on a quad
	// boundary. Clear the flag to allow padding characters in the input.
	state->flags &= ~BASE64_FLAG_DEC_REJECT_PADDING;

	// Decode the remaining bytes.
	return codec->dec(state, src, src_len, dst);
}

/// Encode a section of Base64 input, using the state variable to restart the
/// encoder state machine from where the last call stopped. Accelerate the
/// encoding by parallellizing it over multiple threads with OpenMP.
///
/// This function should generally only be called with buffers larger than a
/// given threshold, because there is a significant startup cost to setting up
/// the OpenMP threads. However, to make testing easier, this function accepts
/// buffers of all lengths.
///
/// \param[in,out] state   Valid pointer to the encoder's state structure.
/// \param[in]     src     Valid pointer to the source buffer.
/// \param[in]     src_len Length of the source buffer in bytes.
/// \param[in,out] dst     Valid pointer to the pointer to the destination
///                        buffer. The pointer to the destination buffer (owned
///                        by the caller) will be updated to point to the next
///                        free byte after encoding, so that the caller can
///                        calculate the number of bytes written.
static void
stream_enc_openmp (struct base64_state *state,
                   const uint8_t       *src,
                   size_t               src_len,
                   uint8_t            **dst)
{
	int num_threads;
	size_t slice_len_src;
	size_t slice_len_dst;

	// If the encoding state is not on the first byte of an input triplet,
	// then first try to encode up to the next triplet boundary.
	if (state->bytes != 0) {

		// Number of bytes to process until the input is aligned.
		const size_t align = 3 - state->bytes;

		// Take a shortcut if the source buffer is too small to align.
		if (src_len < align) {
			codec->enc(state, src, src_len, dst);
			return;
		}

		// Align the input to the next triplet boundary.
		codec->enc(state, src, align, dst);
		src     += align;
		src_len -= align;
	}

	// Request a number of threads but not necessarily get them.
	#pragma omp parallel
	{
		// Get the number of threads used from one thread only,
		// as num_threads is a shared var.
		#pragma omp single
		{
			num_threads = omp_get_num_threads();

			// Split the input string into num_threads parts, each
			// part a multiple of 3 bytes (a triplet).
			const size_t slice_triplets = src_len / (num_threads * 3);

			// Each input triplet generates 4 bytes of output.
			slice_len_src = slice_triplets * 3;
			slice_len_dst = slice_triplets * 4;
		}

		// Single has an implicit barrier for all threads to wait here
		// for the above to complete. Each thread gets a private copy
		// of the initialized state structure.
		#pragma omp for firstprivate(state) schedule(static,1)
		for (int i = 0; i < num_threads; i++) {
			const uint8_t *slice_src =  src + i * slice_len_src;
			uint8_t       *slice_dst = *dst + i * slice_len_dst;

			// Feed each input slice to the stream encoder.
			codec->enc(state, slice_src, slice_len_src, &slice_dst);
		}
	}

	// Consume the thread slices from the source buffer.
	src     += num_threads * slice_len_src;
	src_len -= num_threads * slice_len_src;

	// Add the thread slices to the destination buffer.
	*dst += num_threads * slice_len_dst;

	// Encode the remaining bytes. The initial state can be reused because
	// each thread ended on a triplet boundary.
	codec->enc(state, src, src_len, dst);
}
