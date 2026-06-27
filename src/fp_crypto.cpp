#include "fp_crypto.h"
#include "fp.h"
#include "fp_log.h"
#include <stdlib.h>
#include <string.h>

uint32_t fp_crc32_table[256];

static uint32_t fp_crc32_reflect(uint32_t val, int bits)
{
    uint32_t result = 0;
    for (int i = 0; i < bits; i++) {
        if (val & (1 << i))
            result |= (1 << (bits - 1 - i));
    }
    return result;
}

fp_error_t fp_crypto_crc32_init(void)
{
    uint32_t poly = 0xEDB88320;
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t crc = i;
        for (int j = 0; j < 8; j++) {
            if (crc & 1)
                crc = (crc >> 1) ^ poly;
            else
                crc >>= 1;
        }
        fp_crc32_table[i] = crc;
    }
    return FP_OK;
}

uint32_t fp_crypto_crc32_compute(const uint8_t* data, uint32_t length)
{
    uint32_t crc = 0xFFFFFFFF;
    for (uint32_t i = 0; i < length; i++) {
        crc = fp_crc32_table[(crc ^ data[i]) & 0xFF] ^ (crc >> 8);
    }
    return crc ^ 0xFFFFFFFF;
}

uint32_t fp_crypto_crc32_update(uint32_t crc, const uint8_t* data, uint32_t length)
{
    crc = ~crc;
    for (uint32_t i = 0; i < length; i++) {
        crc = fp_crc32_table[(crc ^ data[i]) & 0xFF] ^ (crc >> 8);
    }
    return ~crc;
}

void fp_crypto_xor_block(uint8_t* data, uint32_t length, const uint8_t* key, uint32_t key_len)
{
    if (!data || !key || key_len == 0)
        return;

    for (uint32_t i = 0; i < length; i++) {
        data[i] ^= key[i % key_len];
    }
}

void fp_crypto_apply_keystream(uint8_t* data, uint32_t length, uint32_t counter)
{
    if (!data)
        return;

    for (uint32_t i = 0; i < length; i++) {
        data[i] ^= (uint8_t)(counter + i);
    }
}

fp_error_t fp_crypto_init_context(fp_crypto_context_t* ctx, const uint8_t* key, uint32_t key_len,
                                   uint32_t flags)
{
    if (!ctx || !key)
        return FP_ERR_INVALID_PARAM;

    memset(ctx, 0, sizeof(fp_crypto_context_t));

    ctx->key = (uint8_t*)malloc(key_len);
    if (!ctx->key)
        return FP_ERR_OUT_OF_MEMORY;

    memcpy(ctx->key, key, key_len);
    ctx->key_length = key_len;

    /* Initialize S-box with key-derived permutation */
    for (uint32_t i = 0; i < FP_DECODER_TABLE_SIZE; i++) {
        ctx->sbox[i] = (uint8_t)i;
    }

    uint32_t j = 0;
    for (uint32_t i = 0; i < FP_DECODER_TABLE_SIZE; i++) {
        j = (j + ctx->sbox[i] + key[i % key_len]) % FP_DECODER_TABLE_SIZE;
        uint8_t tmp = ctx->sbox[i];
        ctx->sbox[i] = ctx->sbox[j];
        ctx->sbox[j] = tmp;
    }

    /* Build inverse S-box */
    for (uint32_t i = 0; i < FP_DECODER_TABLE_SIZE; i++) {
        ctx->inv_sbox[ctx->sbox[i]] = (uint8_t)i;
    }

    ctx->initialized = true;
    return FP_OK;
}

void fp_crypto_free_context(fp_crypto_context_t* ctx)
{
    if (!ctx)
        return;
    free(ctx->key);
    ctx->key = NULL;
    ctx->key_length = 0;
    ctx->initialized = false;
}

fp_error_t fp_crypto_derive_key_hkdf(const uint8_t* salt, uint32_t salt_len,
                                      const uint8_t* ikm, uint32_t ikm_len,
                                      const uint8_t* info, uint32_t info_len,
                                      uint8_t* output, uint32_t output_len)
{
    if (!salt || !ikm || !output || output_len == 0)
        return FP_ERR_INVALID_PARAM;

    uint32_t prk_len = 32;
    uint8_t prk[32];

    memset(prk, 0, sizeof(prk));
    for (uint32_t i = 0; i < prk_len && i < ikm_len; i++) {
        prk[i] = ikm[i] ^ (salt ? salt[i % salt_len] : 0x36);
    }

    uint32_t offset = 0;
    uint8_t counter = 1;
    uint8_t block[32 + 256];

    while (offset < output_len) {
        uint32_t block_size = 0;
        if (offset == 0) {
            block_size = info_len;
            memcpy(block, info, info_len);
            block[info_len] = counter++;
            block_size = info_len + 1;
        } else {
            memcpy(block, prk, prk_len);
            if (info_len > 0) memcpy(block + prk_len, info, info_len);
            block[prk_len + info_len] = counter++;
            block_size = prk_len + info_len + 1;
        }

        for (uint32_t i = 0; i < block_size; i++) {
            block[i] ^= prk[i % prk_len];
        }

        uint32_t copy_len = output_len - offset;
        if (copy_len > prk_len) copy_len = prk_len;
        memcpy(output + offset, block, copy_len);
        offset += copy_len;

        memcpy(prk, block, prk_len);
    }

    return FP_OK;
}

void fp_crypto_xor_with_key_stream(uint8_t* data, uint32_t length,
                                    const uint8_t* key, uint32_t key_len,
                                    uint32_t counter)
{
    if (!data || !key || key_len == 0)
        return;

    for (uint32_t i = 0; i < length; i++) {
        uint32_t key_idx = (counter + i) % key_len;
        data[i] ^= key[key_idx];
    }
}

uint32_t fp_crypto_prng_next(void)
{
    static uint32_t prng_state = 12345;
    prng_state = prng_state * 1103515245 + 12345;
    return (prng_state / 65536) % 32768;
}

void fp_crypto_prng_bytes(uint8_t* output, uint32_t length)
{
    if (!output) return;
    for (uint32_t i = 0; i < length; i++) {
        output[i] = (uint8_t)(fp_crypto_prng_next() & 0xFF);
    }
}

uint32_t fp_crypto_rotl32(uint32_t value, int shift)
{
    shift &= 31;
    return (value << shift) | (value >> (32 - shift));
}

uint32_t fp_crypto_rotr32(uint32_t value, int shift)
{
    shift &= 31;
    return (value >> shift) | (value << (32 - shift));
}

uint32_t fp_crypto_bswap32(uint32_t value)
{
    return ((value & 0xFF) << 24) |
           ((value & 0xFF00) << 8) |
           ((value >> 8) & 0xFF00) |
           ((value >> 24) & 0xFF);
}

uint64_t fp_crypto_bswap64(uint64_t value)
{
    uint32_t lo = (uint32_t)(value & 0xFFFFFFFF);
    uint32_t hi = (uint32_t)(value >> 32);
    return ((uint64_t)fp_crypto_bswap32(lo) << 32) | (uint64_t)fp_crypto_bswap32(hi);
}

uint32_t fp_crypto_compress_16bytes(const uint8_t* input, uint8_t* output)
{
    if (!input || !output) return 0;

    uint32_t written = 0;
    for (uint32_t i = 0; i < 16; i += 2) {
        if (input[i] == input[i + 1]) {
            output[written++] = input[i];
            output[written++] = 0xFF;
        } else {
            output[written++] = input[i];
            output[written++] = input[i + 1];
        }
    }
    return written;
}

extern "C" uint32_t fp_checksum_compute(const uint8_t* data, uint32_t length)
{
    return fp_crypto_crc32_compute(data, length);
}

/* BUG 15: OOB Read in checksum validation
 * The checksum validation reads 'payload_len' bytes from the
 * payload buffer and computes CRC32. However, payload_len comes
 * from the frame header's total_length field, which can be larger
 * than the actual payload buffer. If the header says total_length
 * is large but the actual payload is small, the CRC computation
 * reads past the payload buffer.
 *
 * The validate function doesn't verify payload_len against the
 * actual allocated buffer size - it trusts the header values.
 *
 * To trigger: craft a frame where total_length is much larger
 * than sizeof(header) + extension, but the provided data buffer
 * after the header is small or empty. The checksum compute will
 * read far past the buffer.
 */
extern "C" bool fp_checksum_validate(const fp_frame_header_t* header, const uint8_t* payload, uint32_t payload_len)
{
    if (!header)
        return false;

    uint32_t hdr_size = sizeof(fp_frame_header_t);
    uint32_t ext_size = (uint32_t)header->header_ext_len;

    if (header->total_length < hdr_size + ext_size)
        return false;

    uint32_t expected_payload_len = header->total_length - hdr_size - ext_size;

    uint32_t crc_data_len;
    const uint8_t* crc_data;

    if (payload && payload_len > 0) {
        crc_data = payload;
        /* BUG 15: We use expected_payload_len, not payload_len.
         * If expected_payload_len > payload_len, we read past
         * the buffer. If payload is NULL but payload_len > 0,
         * we also crash. */
        crc_data_len = expected_payload_len;
    } else {
        crc_data = payload;
        crc_data_len = expected_payload_len;
    }

    uint32_t computed = fp_crypto_crc32_compute(crc_data, crc_data_len);
    return computed == header->checksum;
}
