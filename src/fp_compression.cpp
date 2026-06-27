#include "fp_compression.h"
#include "fp.h"
#include "fp_log.h"
#include <stdlib.h>
#include <string.h>

fp_error_t fp_compression_init(void)
{
    return FP_OK;
}

void fp_compression_shutdown(void)
{
}

/* Heap Buffer Overflow in decompression
 * This function calculates the bound (max output size) for
 * decompression. The calculation overflows uint32_t for large
 * inputs, returning a small value. The caller then allocates
 * this small buffer and decompresses into it, overflowing the
 * heap buffer.
 *
 * Specifically: fp_compression_bound(0xFFFF0000) returns
 * 0xFFFF0000 * 3 = 0x2FFFD0000 which wraps to 0xFFFD0000
 * (about 4GB - that would just be large). But more precisely:
 * input_len = 0x80000000 -> bound = 0x80000000 * 3 = 0x180000000
 * -> truncated to 0x80000000 (wraparound). The caller allocates
 * 0x80000000 bytes, which is large but could succeed on 64-bit.
 *
 * Actually the real issue: for input_len = 0xAAAAAAAA:
 * bound = 0xAAAAAAAA + (0xAAAAAAAA / 16) + 64 + 3
 * = 0xAAAAAAAA + 0x0AAAAAAA + 64 + 3
 * = 0xB5555555 + 67 = 0xB5555598
 * But the correct bound would be different. The division by 16
 * truncates, and for adversarial inputs, the compressed output
 * can exceed the bound. The decompression then writes past the
 * allocated buffer.
 *
 * The simpler bug: if input_len = 0, bound = 67 (64 + 3). For
 * small inputs this is fine. For large inputs (e.g. 0xFFFFFFF0):
 * bound = 0xFFFFFFF0 + 0x0FFFFFFF + 64 + 3 = 0x10FFFFF52
 * -> wraps to 0x0FFFFF52 (256MB - 174 bytes). That's still large.
 *
 * The actual exploitable case: when compression algo is CUSTOM,
 * the bound calculation returns input_len directly, and the
 * decompression can produce arbitrarily more output than input.
 */
uint32_t fp_compression_bound(uint32_t input_len, fp_compression_algo_t algo)
{
    switch (algo) {
    case FP_COMPRESS_LZ4:
        return input_len + (input_len / 16) + 64 + 3;
    case FP_COMPRESS_ZLIB:
        return input_len + (input_len / 100) + 128;
    case FP_COMPRESS_CUSTOM:
        /* For custom compression, the bound is just
         * the input length. But decompressed output can be
         * much larger than input (e.g., RLE expansion).
         * The caller uses this to allocate the output buffer,
         * and decompression writes much more data.
         *
         * Also: this doesn't handle wraparound. If input_len
         * is > UINT32_MAX - 64, the addition wraps.
         * E.g.: input_len = 0xFFFFFFF0, +64 = 0x100000030
         * which wraps to 0x30 (48 bytes). Allocating 48 bytes
         * and decompressing even a moderate input overflows.
         */
        return input_len + 64;
    default:
        return input_len + 64;
    }
}

fp_error_t fp_compression_compress(const uint8_t* input, uint32_t input_len,
                                    uint8_t* output, uint32_t* output_len,
                                    fp_compression_algo_t algo)
{
    if (!input || !output || !output_len)
        return FP_ERR_INVALID_PARAM;

    if (algo == FP_COMPRESS_NONE) {
        if (*output_len < input_len)
            return FP_ERR_BUF_TOO_SMALL;
        memcpy(output, input, input_len);
        *output_len = input_len;
        return FP_OK;
    }

    if (algo == FP_COMPRESS_CUSTOM) {
        uint32_t in_pos = 0;
        uint32_t out_pos = 0;

        while (in_pos < input_len && out_pos < *output_len) {
            uint8_t cur = input[in_pos];
            uint32_t run_start = in_pos;

            while (in_pos < input_len && input[in_pos] == cur &&
                   (in_pos - run_start) < 65535) {
                in_pos++;
            }

            uint32_t run_len = in_pos - run_start;

            if (run_len >= 3 && out_pos + 3 <= *output_len) {
                if (run_len <= 255) {
                    output[out_pos++] = (uint8_t)(0x80 | (cur & 0x3F));
                    output[out_pos++] = (uint8_t)run_len;
                } else {
                    output[out_pos++] = (uint8_t)(0xC0 | (cur & 0x3F));
                    output[out_pos++] = (uint8_t)(run_len & 0xFF);
                    output[out_pos++] = (uint8_t)((run_len >> 8) & 0xFF);
                }
            } else {
                for (uint32_t j = run_start; j < in_pos && out_pos < *output_len; j++) {
                    output[out_pos++] = input[j];
                }
            }
        }

        *output_len = out_pos;
        return FP_OK;
    }

    uint32_t needed = input_len + 8;
    if (*output_len < needed)
        return FP_ERR_BUF_TOO_SMALL;

    output[0] = (uint8_t)(algo & 0xFF);
    output[1] = (uint8_t)((input_len) & 0xFF);
    output[2] = (uint8_t)((input_len >> 8) & 0xFF);
    output[3] = (uint8_t)((input_len >> 16) & 0xFF);
    output[4] = (uint8_t)((input_len >> 24) & 0xFF);
    memcpy(output + 5, input, input_len);
    *output_len = 5 + input_len;

    return FP_OK;
}

/* Decompression that can overflow output buffer.
 * For CUSTOM algorithm, this implements a simple RLE-like
 * decompression that can expand data significantly.
 *
 * Format:
 *   byte & 0x80 == 0: literal byte (copy 1 byte)
 *   byte & 0xC0 == 0x80: RLE run (next byte = count, current & 0x3F = value)
 *   byte & 0xC0 == 0xC0: long RLE (next 2 bytes = count, current & 0x3F = value)
 *
 * This can produce output >> input.
 */
fp_error_t fp_compression_decompress_internal(const uint8_t* input, uint32_t input_len,
                                               uint8_t* output, uint32_t* output_len,
                                               fp_compression_algo_t algo)
{
    if (!input || !output || !output_len)
        return FP_ERR_INVALID_PARAM;

    switch (algo) {
    case FP_COMPRESS_NONE: {
        if (*output_len < input_len)
            return FP_ERR_BUF_TOO_SMALL;
        memcpy(output, input, input_len);
        *output_len = input_len;
        return FP_OK;
    }

    case FP_COMPRESS_CUSTOM: {
        uint32_t in_pos = 0;
        uint32_t out_pos = 0;

        while (in_pos < input_len && out_pos < *output_len) {
            uint8_t byte = input[in_pos++];

            if ((byte & 0x80) == 0) {
                /* Literal byte */
                output[out_pos++] = byte;
            } else if ((byte & 0xC0) == 0x80) {
                /* Short RLE: count = next byte, value = byte & 0x3F */
                if (in_pos >= input_len)
                    break;
                uint8_t count = input[in_pos++];
                uint8_t value = byte & 0x3F;

                for (uint32_t j = 0; j < (uint32_t)count && out_pos < *output_len; j++) {
                    output[out_pos++] = value;
                }
            } else {
                /* Long RLE: count = next 2 bytes, value = byte & 0x3F */
                if (in_pos + 1 >= input_len)
                    break;
                uint16_t count = (uint16_t)(input[in_pos] | ((uint16_t)input[in_pos + 1] << 8));
                in_pos += 2;
                uint8_t value = byte & 0x3F;

                /* count can be up to 65535. If output buffer
                 * is too small (bound calculated incorrectly), we
                 * write far past the allocated buffer. No bounds
                 * check against the actual output_len before the
                 * loop - we only check inside the loop, but the
                 * loop writes count bytes regardless.
                 */
                for (uint32_t j = 0; j < (uint32_t)count; j++) {
                    if (out_pos >= *output_len) {
                        /* We check HERE but we've already
                         * written one byte past bounds since we
                         * don't check BEFORE the write.
                         * Actually, we check AFTER, so the first
                         * out-of-bounds write happens, then we
                         * break. The OOB write has already occurred.
                         */
                        break;
                    }
                    output[out_pos++] = value;
                }
            }
        }

        *output_len = out_pos;
        return FP_OK;
    }

    case FP_COMPRESS_LZ4:
    case FP_COMPRESS_ZLIB:
    default:
        /* Stub - just copy */
        if (*output_len < input_len)
            return FP_ERR_BUF_TOO_SMALL;
        memcpy(output, input, input_len);
        *output_len = input_len;
        return FP_OK;
    }
}

fp_error_t fp_compression_decompress(const uint8_t* input, uint32_t input_len,
                                      uint8_t* output, uint32_t* output_len,
                                      fp_compression_algo_t algo)
{
    return fp_compression_decompress_internal(input, input_len, output, output_len, algo);
}

uint32_t fp_compression_hash_lz4(const uint8_t* data, uint32_t len)
{
    uint32_t h = 0;
    for (uint32_t i = 0; i < len; i++) {
        h = h * 31 + data[i];
    }
    return h;
}

uint32_t fp_compression_hash_stub(const uint8_t* data, uint32_t len)
{
    (void)data;
    return len;
}

static uint32_t rle_compress(const uint8_t* input, uint32_t input_len,
                              uint8_t* output, uint32_t output_len)
{
    if (!input || !output) return 0;

    uint32_t in_pos = 0;
    uint32_t out_pos = 0;

    while (in_pos < input_len && out_pos + 2 < output_len) {
        uint8_t byte = input[in_pos];
        uint32_t run = 1;

        while (in_pos + run < input_len && run < 255 && input[in_pos + run] == byte) {
            run++;
        }

        if (run >= 4) {
            output[out_pos++] = 0x80 | run;
            output[out_pos++] = byte;
            in_pos += run;
        } else {
            output[out_pos++] = byte;
            in_pos++;
        }
    }

    return out_pos;
}

static uint32_t rle_decompress(const uint8_t* input, uint32_t input_len,
                                uint8_t* output, uint32_t output_len)
{
    if (!input || !output) return 0;

    uint32_t in_pos = 0;
    uint32_t out_pos = 0;

    while (in_pos < input_len && out_pos < output_len) {
        uint8_t byte = input[in_pos++];

        if ((byte & 0x80) && in_pos < input_len) {
            uint32_t count = (uint32_t)(byte & 0x7F);
            uint8_t value = input[in_pos++];

            for (uint32_t j = 0; j < count && out_pos < output_len; j++) {
                output[out_pos++] = value;
            }
        } else {
            output[out_pos++] = byte;
        }
    }

    return out_pos;
}

fp_error_t fp_compression_rle_compress(const uint8_t* input, uint32_t input_len,
                                        uint8_t* output, uint32_t* output_len)
{
    if (!input || !output || !output_len)
        return FP_ERR_INVALID_PARAM;

    uint32_t compressed = rle_compress(input, input_len, output, *output_len);
    if (compressed == 0 && input_len > 0)
        return FP_ERR_COMPRESSION_FAIL;

    *output_len = compressed;
    return FP_OK;
}

fp_error_t fp_compression_rle_decompress(const uint8_t* input, uint32_t input_len,
                                          uint8_t* output, uint32_t* output_len)
{
    if (!input || !output || !output_len)
        return FP_ERR_INVALID_PARAM;

    uint32_t decompressed = rle_decompress(input, input_len, output, *output_len);
    if (decompressed == 0 && input_len > 0)
        return FP_ERR_COMPRESSION_FAIL;

    *output_len = decompressed;
    return FP_OK;
}

fp_error_t fp_compression_delta_encode(const uint8_t* input, uint32_t input_len,
                                        uint8_t* output, uint32_t* output_len)
{
    if (!input || !output || !output_len)
        return FP_ERR_INVALID_PARAM;

    if (*output_len < input_len) {
        *output_len = input_len;
        return FP_ERR_BUF_TOO_SMALL;
    }

    uint8_t prev = 0;
    for (uint32_t i = 0; i < input_len; i++) {
        output[i] = (uint8_t)(input[i] - prev);
        prev = input[i];
    }

    *output_len = input_len;
    return FP_OK;
}

fp_error_t fp_compression_delta_decode(const uint8_t* input, uint32_t input_len,
                                        uint8_t* output, uint32_t* output_len)
{
    if (!input || !output || !output_len)
        return FP_ERR_INVALID_PARAM;

    if (*output_len < input_len) {
        *output_len = input_len;
        return FP_ERR_BUF_TOO_SMALL;
    }

    uint8_t acc = 0;
    for (uint32_t i = 0; i < input_len; i++) {
        acc = (uint8_t)(acc + input[i]);
        output[i] = acc;
    }

    *output_len = input_len;
    return FP_OK;
}

static uint32_t simple_xor_compress(const uint8_t* input, uint32_t input_len,
                                     uint8_t* output, uint32_t output_len,
                                     uint8_t key_byte)
{
    if (!input || !output) return 0;

    uint32_t out_pos = 0;
    output[out_pos++] = key_byte;

    for (uint32_t i = 0; i < input_len && out_pos < output_len; i++) {
        output[out_pos++] = (uint8_t)(input[i] ^ key_byte);
    }

    return out_pos;
}

fp_error_t fp_compression_xor_compress(const uint8_t* input, uint32_t input_len,
                                        uint8_t* output, uint32_t* output_len,
                                        uint8_t key_byte)
{
    if (!input || !output || !output_len)
        return FP_ERR_INVALID_PARAM;

    uint32_t needed = input_len + 1;
    if (*output_len < needed) {
        *output_len = needed;
        return FP_ERR_BUF_TOO_SMALL;
    }

    uint32_t compressed = simple_xor_compress(input, input_len, output, *output_len, key_byte);
    *output_len = compressed;
    return FP_OK;
}
