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

/* Estimate the maximum possible decompressed size for a given
 * compression algorithm and input length. Used to pre-allocate
 * the output buffer before decompression. */
uint32_t fp_compression_bound(uint32_t input_len, fp_compression_algo_t algo)
{
    switch (algo) {
    case FP_COMPRESS_LZ4:
        return input_len + (input_len / 16) + 64 + 3;
    case FP_COMPRESS_ZLIB:
        return input_len + (input_len / 100) + 128;
    case FP_COMPRESS_CUSTOM:
        /* For custom RLE-based compression, the worst-case
         * expansion can be significant. Use input_len directly
         * as a rough bound, noting that decompressed output may
         * exceed this value. */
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

/* Decompress data using the specified algorithm.
 * For CUSTOM mode, uses a simple RLE-like scheme:
 *
 * Format:
 *   byte & 0x80 == 0: literal byte
 *   byte & 0xC0 == 0x80: short RLE run
 *   byte & 0xC0 == 0xC0: long RLE run (2-byte count)
 *
 * Output buffer must be large enough to hold decompressed data.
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

                /* Expand RLE run: write count copies of value.
                 * Long runs can expand significantly, so the output
                 * buffer should be pre-sized accordingly. */
                for (uint32_t j = 0; j < (uint32_t)count; j++) {
                    if (out_pos >= *output_len) {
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
