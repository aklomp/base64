#ifndef LIBBASE64_H
#define LIBBASE64_H

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

// Platform-dependent symbol visibility macros.
#if defined(_WIN32) || defined(__CYGWIN__)
#  define AKBASE64_SYMBOL_IMPORT   __declspec(dllimport)
#  define AKBASE64_SYMBOL_EXPORT   __declspec(dllexport)
#elif __GNUC__ >= 4
#  define AKBASE64_SYMBOL_IMPORT   __attribute__ ((visibility ("default")))
#  define AKBASE64_SYMBOL_EXPORT   __attribute__ ((visibility ("default")))
#else
#  define AKBASE64_SYMBOL_IMPORT
#  define AKBASE64_SYMBOL_EXPORT
#endif

// Assign visibility macros depending on the library's build mode (static
// archive or shared library).
#if defined(BASE64_STATIC_DEFINE)
#  define AKBASE64_EXPORT extern
#else
#  if defined(AKBASE64_EXPORTS) // defined if we are building the shared library
#    define AKBASE64_EXPORT AKBASE64_SYMBOL_EXPORT extern
#  else
#    define AKBASE64_EXPORT AKBASE64_SYMBOL_IMPORT extern
#  endif
#endif

/// Calculate the required buffer length in bytes needed to encode a given
/// plaintext buffer. This is 4/3 of the plaintext length, rounded up to the
/// next multiple of four bytes.
#define AKBASE64_ENC_BUFFER_LENGTH(PLAINTEXT_LENGTH) \
	((size_t) ((((((PLAINTEXT_LENGTH) - 1U) * 4U) / 3U) + 4U) / 4U) * 4U)

/// Calculate the required buffer length in bytes needed to decode a given
/// encoded buffer. This is an upper bound, assuming that the input length
/// can contain padding characters.
#define AKBASE64_DEC_BUFFER_LENGTH(ENCODED_LENGTH) \
	((size_t) (((ENCODED_LENGTH) * 3U) / 4U))

#ifdef __cplusplus
extern "C" {
#endif

/// Enumeration of all architecture-specific codecs defined by the library.
/// Members can be added and removed between library releases, so only use the
/// defined constants and do not rely on the numeric values. The first member
/// (plain architecture) is an exception. Because it is available on all
/// architectures, it will always be defined as the first member (with a value
/// of zero) to support static initialization.
enum akbase64_arch {

	/// The "plain" codec is portable across all platforms because it uses
	/// standard C integer types. It is the fallback codec. This is always
	/// the first element in this enumerate.
	AKBASE64_ARCH_PLAIN,

	/// SIMD architectures. This set of members may change.
	AKBASE64_ARCH_AVX,
	AKBASE64_ARCH_AVX2,
	AKBASE64_ARCH_AVX512,
	AKBASE64_ARCH_NEON32,
	AKBASE64_ARCH_NEON64,
	AKBASE64_ARCH_SSE41,
	AKBASE64_ARCH_SSE42,
	AKBASE64_ARCH_SSSE3,

	/// Number of members of this enumeration. Must always be at the end.
	AKBASE64_ARCH_count
};

/// Opaque forward declaration of the codec functions, for internal use.
struct akbase64_codec_fn;

/// Structure to define properties of one architecture-specific codec.
struct akbase64_codec {

	/// Short name of the codec as a zero-terminated string.
	const char *name;

	/// Pointer to an opaque structure containing pointers to the codec's
	/// stream decoder and encoder functions.
	const struct akbase64_codec_fn *fn;

	/// Whether the codec is compiled in and able to function.
	/// Importantly, this flag only indicates compile-time availability,
	/// *not* runtime availability. A set flag does *not* imply that the
	/// codec is also runnable on the end user's machine! It could be that
	/// the codec has been compiled in, but the end user's machine lacks
	/// the required architectural support to actually run it.
	bool avail;
};

/// State structure, used internally by the streaming functions to store a
/// small amount of state between calls. Do not modify this structure's
/// contents directly, except where noted. Use the stream init functions to
/// initialize it. The structure is defined publicly mainly to facilitate
/// static allocation.
struct akbase64_state {

	/// Pointer to the architecture-specific acceleration codec to use.
	const struct akbase64_codec *codec;

	/// Size in bytes that the length of a source buffer must have or
	/// exceed to select an OpenMP codepath (if compiled in). This value
	/// may be modified by the user.
	size_t openmp_threshold;

	/// Zero-based index of the next input byte within the input triplet
	/// (during encoding) or quad (during decoding).
	uint8_t bytes;

	/// Bits to be carried over from the previous input byte to the next.
	uint8_t carry;

	/// Internal processing flags.
	uint8_t flags;
};

/// Codec structure declarations. These are the codecs built by the library.
/// Not all of them will be runnable on the end user's machine.
AKBASE64_EXPORT const struct akbase64_codec akbase64_codec_avx;
AKBASE64_EXPORT const struct akbase64_codec akbase64_codec_avx2;
AKBASE64_EXPORT const struct akbase64_codec akbase64_codec_avx512;
AKBASE64_EXPORT const struct akbase64_codec akbase64_codec_neon32;
AKBASE64_EXPORT const struct akbase64_codec akbase64_codec_neon64;
AKBASE64_EXPORT const struct akbase64_codec akbase64_codec_plain;
AKBASE64_EXPORT const struct akbase64_codec akbase64_codec_sse41;
AKBASE64_EXPORT const struct akbase64_codec akbase64_codec_sse42;
AKBASE64_EXPORT const struct akbase64_codec akbase64_codec_ssse3;

/// Table of architecture-specific codecs. Library users can iterate over this
/// table at runtime to inspect which codecs have been compiled in to the
/// library. The table can be indexed with members of `enum akbase64_arch`, and
/// the table has `AKBASE64_ARCH_count` entries.
AKBASE64_EXPORT const struct akbase64_codec *
akbase64_codec_table[];

/// Perform runtime feature detection to choose an appropriate acceleration
/// codec. Appropriate means that the codec is both available (has been
/// compiled in) and has the best performance on the runtime system. The user
/// can cache the returned pointer and use it directly in subsequent calls to
/// this library.
///
/// Use of this function is discouraged as the built-in feature detection is
/// fairly rudimentary. It is the area where most bugs are found. The user is
/// encouraged to perform their own feature detection at the application level,
/// and call the library with one of the predefined codec structures.
///
/// \return Valid pointer to an appropriate acceleration codec.
AKBASE64_EXPORT const struct akbase64_codec *
akbase64_codec_choose (void);

/// Base64-encode a given source buffer of a given length into the given
/// destination buffer, and report the number of bytes written. This is a
/// one-shot function that encodes a whole buffer at once.
///
/// \param[in]  src     Pointer to the source buffer.
/// \param[in]  src_len Length of the source buffer in bytes.
/// \param[out] dst     Pointer to the destination buffer, allocated by the
///                     caller. The length of the buffer should be at least 4/3
///                     the length of the source buffer, rounded upwards to the
///                     next multiple of four.
/// \param[out] dst_len Number of bytes written to the destination buffer.
/// \param[in]  codec   Pointer to one of the predefined acceleration codec
///                     structures, or NULL to perform runtime feature
///                     detection. (Discouraged, see akbase64_codec_choose.)
AKBASE64_EXPORT void
akbase64_encode (const void                  *src,
                 size_t                       src_len,
                 void                        *dst,
                 size_t                      *dst_len,
                 const struct akbase64_codec *codec);

/// Base64-decode a given source buffer of a given length into the given
/// destination buffer, and report the number of bytes written. This is a
/// one-shot function that decodes a whole buffer at once.
/// The source data is checked for validity, meaning that all characters are
/// checked to see if they belong to the Base64 alphabet, and any errors are
/// reported.
///
/// \param[in]  src     Pointer to the source buffer.
/// \param[in]  src_len Length of the source buffer in bytes.
/// \param[out] dst     Pointer to the destination buffer, allocated by the
///                     caller. The length of the buffer should be at least 3/4
///                     the length of the source buffer.
/// \param[out] dst_len Number of bytes written to the destination buffer.
/// \param[in]  codec   Pointer to one of the predefined acceleration codec
///                     structures, or NULL to perform runtime feature
///                     detection. (Discouraged, see akbase64_codec_choose.)
///
/// \retval true  Decoding was successful.
/// \retval false A decoding error occurred. This can mean that a character was
///               encountered that is not in the Base64 alphabet, or that the
///               stream does not end on a 4-byte boundary.
AKBASE64_EXPORT bool
akbase64_decode (const void                  *src,
                 size_t                       src_len,
                 void                        *dst,
                 size_t                      *dst_len,
                 const struct akbase64_codec *codec);

/// Initialize the state structure before starting a stream encoding operation.
///
/// \param[out] state Pointer to the state structure to initialize.
/// \param[in]  codec Pointer to one of the predefined acceleration codec
///                   structures, or NULL to perform runtime feature detection.
///                   (Discouraged, see akbase64_codec_choose).
AKBASE64_EXPORT void
akbase64_stream_encode_init (struct akbase64_state       *state,
                             const struct akbase64_codec *codec);

/// Base64-encode a given source buffer of a given length into the given
/// destination buffer, and report the number of bytes written by this call.
/// Encoding always succeeds because, unlike decoding, there are no format
/// restrictions on the input data. Any binary data is acceptable.
/// This function works on streams, which means that the user can feed it a
/// source buffer in incremental blocks, and get back an incremental block of
/// output data. The function remembers its state between calls and can
/// continue from where the previous call stopped.
/// Note that the function does *not* remember its position in the destination
/// buffer between calls. The user is responsible for updating the destination
/// pointer between calls. This is a deliberate design decision that allows
/// things like parallellized encoding, or encoding to the same output buffer.
///
/// \param[in,out] state   Pointer to the state structure, which must be
///                        initialized before the first call to this function
///                        and be passed unmodified to subsequent calls.
/// \param[in]     src     Pointer to the source buffer.
/// \param[in]     src_len Length of the source buffer in bytes.
/// \param[out]    dst     Pointer to the destination buffer, more specifically
///                        to the first byte to be written by this function in
///                        this call. The user is responsible for updating
///                        (usually by incrementing) the destination buffer
///                        pointer between calls to this function. The length
///                        of the buffer should be at least 4/3 of the length
///                        of the source buffer, rounded upwards to the next
///                        multiple of four.
/// \param[out]    dst_len Number of bytes written to the destination buffer by
///                        this function call. Note that this is *not* the
///                        *total* number of bytes written for the stream.
AKBASE64_EXPORT void
akbase64_stream_encode (struct akbase64_state *state,
                        const void            *src,
                        size_t                 src_len,
                        void                  *dst,
                        size_t                *dst_len);

/// Terminate a Base64 encoding session by writing out padding characters to
/// ensure that the output ends on a 4-byte boundary.
///
/// \param[in,out] state   Pointer to the state structure, which must remain
///                        unmodified from earlier calls to
///                        `akbase64_stream_encode()`.
/// \param[out]    dst     Pointer to the destination buffer, more specifically
///                        to the first byte to be written by this function in
///                        this call. The user is responsible for updating
///                        (usually by incrementing) the destination buffer
///                        pointer before calling this function.
/// \param[out]    dst_len Number of bytes written to the destination buffer by
///                        this function call. Note that this is *not* the
///                        *total* number of bytes written for the stream.
AKBASE64_EXPORT void
akbase64_stream_encode_final (struct akbase64_state *state,
                              void                  *dst,
                              size_t                *dst_len);

/// Initialize the state structure before starting a stream decoding operation.
///
/// \param[out] state Pointer to the state structure to initialize.
/// \param[in]  codec Pointer to one of the predefined acceleration codec
///                   structures, or NULL to perform runtime feature detection.
///                   (Discouraged, see akbase64_codec_choose).
AKBASE64_EXPORT void
akbase64_stream_decode_init (struct akbase64_state       *state,
                             const struct akbase64_codec *codec);

/// Base64-decode a given source buffer of a given length into the given
/// destination buffer, and report the number of bytes written by this call.
/// This function works on streams, which means that the user can feed it a
/// source buffer in incremental blocks, and get back an incremental block of
/// output data. The function remembers its state between calls and can
/// continue from where the previous call stopped.
/// Note that the function does *not* remember its position in the destination
/// buffer between calls. The user is responsible for updating the destination
/// pointer between calls. This is a deliberate design decision that allows
/// things like parallellized decoding, or decoding to the same output buffer.
///
/// \param[in,out] state   Pointer to the state structure, which must be
///                        initialized before the first call to this function
///                        and be passed unmodified to subsequent calls.
/// \param[in]     src     Pointer to the source buffer.
/// \param[in]     src_len Length of the source buffer in bytes.
/// \param[out]    dst     Pointer to the destination buffer, more specifically
///                        to the first byte to be written by this function in
///                        this call. The user is responsible for updating
///                        (usually by incrementing) the destination buffer
///                        pointer between calls to this function. The length
///                        of the buffer should be at least 3/4 of the length
///                        of the source buffer.
/// \param[out]    dst_len Number of bytes written to the destination buffer by
///                        this function call. Note that this is *not* the
///                        *total* number of bytes written for the stream.
///
/// \retval true  Decoding was successful.
/// \retval false A decoding error occurred: a character was encountered that
///               is not in the Base64 alphabet.
AKBASE64_EXPORT bool
akbase64_stream_decode (struct akbase64_state *state,
                        const void            *src,
                        size_t                 src_len,
                        void                  *dst,
                        size_t                *dst_len);

/// Terminate a Base64 decoding session by checking that the input ends on a
/// 4-byte boundary.
///
/// \param[in] state Pointer to the state structure, which must remain
///                  unmodified from earlier calls to
///                  `akbase64_stream_decode()`.
///
/// \retval true  The decoding is successful.
/// \retval false The decoding fails due to incorrect termination.
AKBASE64_EXPORT bool
akbase64_stream_decode_final (const struct akbase64_state *state);

#ifdef __cplusplus
}
#endif

#endif /* LIBBASE64_H */
