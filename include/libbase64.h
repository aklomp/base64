#ifndef LIBBASE64_H
#define LIBBASE64_H

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

// Platform-dependent symbol visibility macros.
#if defined(_WIN32) || defined(__CYGWIN__)
#  define BASE64_SYMBOL_IMPORT   __declspec(dllimport)
#  define BASE64_SYMBOL_EXPORT   __declspec(dllexport)
#  define BASE64_SYMBOL_PRIVATE
#elif __GNUC__ >= 4
#  define BASE64_SYMBOL_IMPORT   __attribute__ ((visibility ("default")))
#  define BASE64_SYMBOL_EXPORT   __attribute__ ((visibility ("default")))
#  define BASE64_SYMBOL_PRIVATE  __attribute__ ((visibility ("hidden")))
#else
#  define BASE64_SYMBOL_IMPORT
#  define BASE64_SYMBOL_EXPORT
#  define BASE64_SYMBOL_PRIVATE
#endif

// Assign visibility macros depending on the library's build mode (static
// archive or shared library).
#if defined(BASE64_STATIC_DEFINE)
#  define BASE64_EXPORT
#  define BASE64_NO_EXPORT
#else
#  if defined(BASE64_EXPORTS) // defined if we are building the shared library
#    define BASE64_EXPORT BASE64_SYMBOL_EXPORT
#  else
#    define BASE64_EXPORT BASE64_SYMBOL_IMPORT
#  endif
#  define BASE64_NO_EXPORT BASE64_SYMBOL_PRIVATE
#endif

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

/* These are the flags that can be passed in the `flags` argument. The values
 * below force the use of a given codec, even if that codec is a no-op in the
 * current build. Used in testing. Set to 0 for the default behavior, which is
 * runtime feature detection on x86, a compile-time fixed codec on ARM, and
 * the plain codec on other platforms: */
#define BASE64_FORCE_AVX2	(1 << 0)
#define BASE64_FORCE_NEON32	(1 << 1)
#define BASE64_FORCE_NEON64	(1 << 2)
#define BASE64_FORCE_PLAIN	(1 << 3)
#define BASE64_FORCE_SSSE3	(1 << 4)
#define BASE64_FORCE_SSE41	(1 << 5)
#define BASE64_FORCE_SSE42	(1 << 6)
#define BASE64_FORCE_AVX	(1 << 7)
#define BASE64_FORCE_AVX512	(1 << 8)

/* Bitmask that is a bitwise union of all architecture force flags. */
#define BASE64_FLAGS_ARCH_MASK ((1 << 9) - 1)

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
/// contents directly. Use the stream init functions to initialize it. The
/// structure is defined publicly mainly to facilitate static allocation.
struct akbase64_state {

	/// Pointer to the architecture-specific acceleration codec to use.
	const struct akbase64_codec *codec;

	/// Size in bytes that the length of a source buffer must have or
	/// exceed to select an OpenMP codepath (if compiled in).
	size_t openmp_threshold;

	/// Zero-based index of the next input byte within the input triplet
	/// (during encoding) or quad (during decoding).
	uint8_t bytes;

	/// Bits to be carried over from the previous input byte to the next.
	uint8_t carry;

	/// Internal processing flags.
	uint32_t flags;
};

/// Codec structure declarations. These are the codecs built by the library.
/// Not all of them will be runnable on the end user's machine.
BASE64_EXPORT extern const struct akbase64_codec akbase64_codec_avx;
BASE64_EXPORT extern const struct akbase64_codec akbase64_codec_avx2;
BASE64_EXPORT extern const struct akbase64_codec akbase64_codec_avx512;
BASE64_EXPORT extern const struct akbase64_codec akbase64_codec_neon32;
BASE64_EXPORT extern const struct akbase64_codec akbase64_codec_neon64;
BASE64_EXPORT extern const struct akbase64_codec akbase64_codec_plain;
BASE64_EXPORT extern const struct akbase64_codec akbase64_codec_sse41;
BASE64_EXPORT extern const struct akbase64_codec akbase64_codec_sse42;
BASE64_EXPORT extern const struct akbase64_codec akbase64_codec_ssse3;

/// Table of architecture-specific codecs. Library users can iterate over this
/// table at runtime to inspect which codecs have been compiled in to the
/// library. The table can be indexed with members of `enum akbase64_arch`, and
/// the table has `AKBASE64_ARCH_count` entries.
BASE64_EXPORT extern const struct akbase64_codec *
akbase64_codec_table[];

/* Wrapper function to encode a plain string of given length. Output is written
 * to *out without trailing zero. Output length in bytes is written to *outlen.
 * The buffer in `out` has been allocated by the caller and is at least 4/3 the
 * size of the input. See above for `flags`; set to 0 for default operation: */
BASE64_EXPORT extern void
base64_encode (const void *src,
               size_t      src_len,
               void       *dst,
               size_t     *dst_len,
               int         flags);

/* Call this before calling base64_stream_encode() to init the state. See above
 * for `flags`; set to 0 for default operation: */
BASE64_EXPORT extern void
base64_stream_encode_init (struct akbase64_state *state,
                           int                    flags);

/* Encodes the block of data of given length at `src`, into the buffer at
 * `out`. Caller is responsible for allocating a large enough out-buffer; it
 * must be at least 4/3 the size of the in-buffer, but take some margin. Places
 * the number of new bytes written into `outlen` (which is set to zero when the
 * function starts). Does not zero-terminate or finalize the output. */
BASE64_EXPORT extern void
base64_stream_encode (struct akbase64_state *state,
                      const void            *src,
                      size_t                 src_len,
                      void                  *dst,
                      size_t                *dst_len);

/* Finalizes the output begun by previous calls to `base64_stream_encode()`.
 * Adds the required end-of-stream markers if appropriate. `outlen` is modified
 * and will contain the number of new bytes written at `out` (which will quite
 * often be zero). */
BASE64_EXPORT extern void
base64_stream_encode_final (struct akbase64_state *state,
                            void                  *dst,
                            size_t                *dst_len);

/* Wrapper function to decode a plain string of given length. Output is written
 * to *out without trailing zero. Output length in bytes is written to *outlen.
 * The buffer in `out` has been allocated by the caller and is at least 3/4 the
 * size of the input. See above for `flags`, set to 0 for default operation: */
BASE64_EXPORT extern int
base64_decode (const void *src,
               size_t      src_len,
               void       *dst,
               size_t     *dst_len,
               int         flags);

/* Call this before calling base64_stream_decode() to init the state. See above
 * for `flags`; set to 0 for default operation: */
BASE64_EXPORT extern void
base64_stream_decode_init (struct akbase64_state *state,
                           int                    flags);

/* Decodes the block of data of given length at `src`, into the buffer at
 * `out`. Caller is responsible for allocating a large enough out-buffer; it
 * must be at least 3/4 the size of the in-buffer, but take some margin. Places
 * the number of new bytes written into `outlen` (which is set to zero when the
 * function starts). Does not zero-terminate the output. Returns 1 if all is
 * well, and 0 if a decoding error was found, such as an invalid character.
 * Returns -1 if the chosen codec is not included in the current build. Used by
 * the test harness to check whether a codec is available for testing. */
BASE64_EXPORT extern int
base64_stream_decode (struct akbase64_state *state,
                      const void            *src,
                      size_t                 src_len,
                      void                  *dst,
                      size_t                *dst_len);

#ifdef __cplusplus
}
#endif

#endif /* LIBBASE64_H */
