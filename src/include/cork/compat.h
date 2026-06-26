#ifndef CORK_COMPAT_H
#define CORK_COMPAT_H

#include "cork/types.h"
#include <stdarg.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_MSC_VER)
#define CORK_INLINE __inline
#define CORK_FORCEINLINE __forceinline
#define CORK_ALIGN(x) __declspec(align(x))
#define CORK_UNUSED
#define CORK_WARN_UNUSED
#define CORK_PRINTF_FORMAT(a, b)
#elif defined(__GNUC__) || defined(__clang__)
#define CORK_INLINE inline
#define CORK_FORCEINLINE inline __attribute__((always_inline))
#define CORK_ALIGN(x) __attribute__((aligned(x)))
#define CORK_UNUSED __attribute__((unused))
#define CORK_WARN_UNUSED __attribute__((warn_unused_result))
#define CORK_PRINTF_FORMAT(a, b) __attribute__((format(printf, a, b)))
#else
#define CORK_INLINE inline
#define CORK_FORCEINLINE inline
#define CORK_ALIGN(x)
#define CORK_UNUSED
#define CORK_WARN_UNUSED
#define CORK_PRINTF_FORMAT(a, b)
#endif

#if defined(_WIN32) || defined(_WIN64)
#define CORK_WINDOWS 1
#define CORK_EXPORT __declspec(dllexport)
#define CORK_IMPORT __declspec(dllimport)
#else
#define CORK_WINDOWS 0
#define CORK_EXPORT __attribute__((visibility("default")))
#define CORK_IMPORT
#endif

#if !defined(CORK_EXPORT)
#define CORK_EXPORT
#endif

#if !defined(CORK_IMPORT)
#define CORK_IMPORT
#endif

#define CORK_ARRAY_SIZE(x) (sizeof(x) / sizeof((x)[0]))
#define CORK_MIN(a, b) ((a) < (b) ? (a) : (b))
#define CORK_MAX(a, b) ((a) > (b) ? (a) : (b))
#define CORK_CLAMP(x, lo, hi) ((x) < (lo) ? (lo) : ((x) > (hi) ? (hi) : (x)))
#define CORK_ABS(x) ((x) < 0 ? -(x) : (x))
#define CORK_SWAP(a, b, type) do { type _tmp = a; a = b; b = _tmp; } while(0)
#define CORK_IS_POW2(x) ((x) && !((x) & ((x) - 1)))
#define CORK_ALIGN_UP(x, a) (((x) + (a) - 1) & ~((a) - 1))
#define CORK_ALIGN_DOWN(x, a) ((x) & ~((a) - 1))

typedef int (*cork_compare_fn)(const void *a, const void *b, void *userdata);

uint32_t cork_compat_next_pow2(uint32_t v);
int cork_compat_strcasecmp(const char *a, const char *b);
int cork_compat_strncasecmp(const char *a, const char *b, uint32_t n);
char *cork_compat_strlcpy(char *dst, const char *src, uint32_t n);
char *cork_compat_strlcat(char *dst, const char *src, uint32_t n);
int cork_compat_snprintf(char *buf, uint32_t n, const char *fmt, ...);
int cork_compat_vsnprintf(char *buf, uint32_t n, const char *fmt, va_list ap);
#define cork_snprintf cork_compat_snprintf
#define cork_vsnprintf cork_compat_vsnprintf
uint32_t cork_compat_utf8_decode(const uint8_t *input, uint32_t *codepoint);
uint32_t cork_compat_utf8_encode(uint32_t codepoint, uint8_t *output);
uint32_t cork_compat_base64_encode(const uint8_t *input, uint32_t input_len, char *output, uint32_t output_len);
uint32_t cork_compat_base64_decode(const char *input, uint32_t input_len, uint8_t *output, uint32_t output_len);
uint32_t cork_compat_hex_encode(const uint8_t *input, uint32_t input_len, char *output, uint32_t output_len);
uint32_t cork_compat_hex_decode(const char *input, uint32_t input_len, uint8_t *output, uint32_t output_len);
bool cork_compat_is_valid_utf8(const uint8_t *data, uint32_t len);
uint32_t cork_compat_utf8_strlen(const uint8_t *data, uint32_t len);
uint32_t cork_compat_url_decode(const char *input, uint32_t input_len, char *output, uint32_t output_len);
uint32_t cork_compat_url_encode(const char *input, uint32_t input_len, char *output, uint32_t output_len);
uint32_t cork_compat_escape_json(const char *input, uint32_t input_len, char *output, uint32_t output_len);
uint32_t cork_compat_escape_html(const char *input, uint32_t input_len, char *output, uint32_t output_len);

#ifdef __cplusplus
}
#endif

#endif



/* end of compat.h */


