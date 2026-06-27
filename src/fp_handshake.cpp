#include "fp_handshake.h"
#include "fp_crypto.h"
#include "fp_log.h"
#include <stdlib.h>
#include <string.h>

static void generate_nonce(uint32_t nonce[8])
{
    for (uint32_t i = 0; i < 8; i++) {
        nonce[i] = (uint32_t)((uintptr_t)&nonce ^ (uint32_t)(i * 2654435761U));
    }
}

fp_error_t fp_handshake_init(fp_handshake_t* hs, uint32_t session_id, bool initiator)
{
    if (!hs)
        return FP_ERR_INVALID_PARAM;

    memset(hs, 0, sizeof(fp_handshake_t));
    hs->version = FP_HANDSHAKE_VERSION;
    hs->state = FP_HANDSHAKE_INIT;
    hs->session_id = session_id;
    hs->initiated = initiator;
    hs->timeout = FP_HANDSHAKE_TIMEOUT;
    hs->auth_method = FP_AUTH_PSK;
    hs->keyex_method = FP_KEYEX_DH;
    hs->compression = FP_COMPRESS_NONE;
    hs->cipher = FP_CIPHER_AES256;

    if (initiator) {
        generate_nonce(hs->nonce);
        hs->state = FP_HANDSHAKE_HELLO_SENT;
    }

    return FP_OK;
}

void fp_handshake_reset(fp_handshake_t* hs)
{
    if (!hs)
        return;

    free(hs->certificate);
    free(hs->auth_data);
    free(hs->key_material);

    memset(hs, 0, sizeof(fp_handshake_t));
    hs->state = FP_HANDSHAKE_INIT;
}

fp_error_t fp_handshake_generate_hello(fp_handshake_t* hs, uint8_t* out, uint32_t* out_len)
{
    if (!hs || !out || !out_len)
        return FP_ERR_INVALID_PARAM;

    uint32_t needed = 48;
    if (*out_len < needed) {
        *out_len = needed;
        return FP_ERR_BUF_TOO_SMALL;
    }

    uint32_t pos = 0;
    out[pos++] = (uint8_t)(hs->version & 0xFF);
    out[pos++] = (uint8_t)((hs->version >> 8) & 0xFF);
    out[pos++] = (uint8_t)(hs->auth_method & 0xFF);
    out[pos++] = (uint8_t)(hs->keyex_method & 0xFF);
    out[pos++] = (uint8_t)(hs->compression & 0xFF);
    out[pos++] = (uint8_t)(hs->cipher & 0xFF);
    out[pos++] = (uint8_t)(hs->flags & 0xFF);
    out[pos++] = (uint8_t)((hs->flags >> 8) & 0xFF);

    for (uint32_t i = 0; i < 8; i++) {
        out[pos++] = (uint8_t)(hs->nonce[i] & 0xFF);
        out[pos++] = (uint8_t)((hs->nonce[i] >> 8) & 0xFF);
        out[pos++] = (uint8_t)((hs->nonce[i] >> 16) & 0xFF);
        out[pos++] = (uint8_t)((hs->nonce[i] >> 24) & 0xFF);
    }

    *out_len = pos;
    hs->step_count++;
    return FP_OK;
}

fp_error_t fp_handshake_parse_hello(fp_handshake_t* hs, const uint8_t* data, uint32_t length)
{
    if (!hs || !data)
        return FP_ERR_INVALID_PARAM;

    if (length < 48)
        return FP_ERR_BUF_TOO_SMALL;

    uint32_t pos = 0;
    uint32_t version = (uint32_t)data[pos] | ((uint32_t)data[pos + 1] << 8);
    pos += 2;

    if (version != FP_HANDSHAKE_VERSION) {
        fp_log_write_fmt(FP_LOG_LEVEL_WARN, "Handshake version mismatch: got %u, expected %u",
                         version, FP_HANDSHAKE_VERSION);
        return FP_ERR_BAD_VERSION;
    }

    hs->auth_method = (fp_auth_method_t)data[pos++];
    hs->keyex_method = (fp_keyex_method_t)data[pos++];
    hs->compression = (fp_compression_algo_t)data[pos++];
    hs->cipher = (fp_cipher_algo_t)data[pos++];
    hs->flags = (uint32_t)data[pos] | ((uint32_t)data[pos + 1] << 8);
    pos += 2;

    for (uint32_t i = 0; i < 8; i++) {
        hs->nonce[i] = (uint32_t)data[pos] |
                        ((uint32_t)data[pos + 1] << 8) |
                        ((uint32_t)data[pos + 2] << 16) |
                        ((uint32_t)data[pos + 3] << 24);
        pos += 4;
    }

    hs->state = FP_HANDSHAKE_HELLO_RECEIVED;
    hs->step_count++;
    return FP_OK;
}

fp_error_t fp_handshake_generate_auth(fp_handshake_t* hs, uint8_t* out, uint32_t* out_len)
{
    if (!hs || !out || !out_len)
        return FP_ERR_INVALID_PARAM;

    uint32_t needed = 32;
    if (*out_len < needed) {
        *out_len = needed;
        return FP_ERR_BUF_TOO_SMALL;
    }

    uint32_t pos = 0;
    uint32_t auth_token = 0xDEADBEEF ^ hs->nonce[0];

    for (uint32_t i = 0; i < 8; i++) {
        out[pos++] = (uint8_t)(auth_token & 0xFF);
        out[pos++] = (uint8_t)((auth_token >> 8) & 0xFF);
        out[pos++] = (uint8_t)((auth_token >> 16) & 0xFF);
        out[pos++] = (uint8_t)((auth_token >> 24) & 0xFF);
        auth_token = (auth_token * 31) ^ (hs->nonce[i] + i);
    }

    *out_len = pos;
    hs->state = FP_HANDSHAKE_AUTH_SENT;
    hs->step_count++;
    return FP_OK;
}

fp_error_t fp_handshake_verify_auth(fp_handshake_t* hs, const uint8_t* data, uint32_t length)
{
    if (!hs || !data)
        return FP_ERR_INVALID_PARAM;

    if (length < 32)
        return FP_ERR_BUF_TOO_SMALL;

    uint32_t expected = 0xDEADBEEF ^ hs->nonce[0];
    uint32_t received;

    for (uint32_t i = 0; i < 8; i++) {
        received = (uint32_t)data[i * 4] |
                   ((uint32_t)data[i * 4 + 1] << 8) |
                   ((uint32_t)data[i * 4 + 2] << 16) |
                   ((uint32_t)data[i * 4 + 3] << 24);

        if (i == 0 && received != expected) {
            fp_log_write_fmt(FP_LOG_LEVEL_WARN, "Auth verification failed");
            hs->state = FP_HANDSHAKE_FAILED;
            return FP_ERR_SECURITY_ERROR;
        }
    }

    hs->state = FP_HANDSHAKE_AUTH_RECEIVED;
    hs->step_count++;
    return FP_OK;
}

fp_error_t fp_handshake_generate_keyex(fp_handshake_t* hs, uint8_t* out, uint32_t* out_len)
{
    if (!hs || !out || !out_len)
        return FP_ERR_INVALID_PARAM;

    uint32_t needed = 64;
    if (*out_len < needed) {
        *out_len = needed;
        return FP_ERR_BUF_TOO_SMALL;
    }

    uint32_t pos = 0;
    uint32_t dh_private = hs->nonce[0] ^ hs->nonce[3] ^ hs->nonce[5];

    for (uint32_t i = 0; i < 16; i++) {
        uint32_t val = dh_private * (i + 1) ^ (hs->nonce[i % 8] << (i % 4));
        out[pos++] = (uint8_t)(val & 0xFF);
        out[pos++] = (uint8_t)((val >> 8) & 0xFF);
        out[pos++] = (uint8_t)((val >> 16) & 0xFF);
        out[pos++] = (uint8_t)((val >> 24) & 0xFF);
    }

    *out_len = pos;
    hs->state = FP_HANDSHAKE_KEYEX_SENT;
    hs->step_count++;
    return FP_OK;
}

fp_error_t fp_handshake_process_keyex(fp_handshake_t* hs, const uint8_t* data, uint32_t length)
{
    if (!hs || !data)
        return FP_ERR_INVALID_PARAM;

    if (length < 64)
        return FP_ERR_BUF_TOO_SMALL;

    if (hs->key_material) {
        free(hs->key_material);
    }

    hs->key_material = (uint8_t*)malloc(length);
    if (!hs->key_material)
        return FP_ERR_OUT_OF_MEMORY;

    memcpy(hs->key_material, data, length);
    hs->key_len = length;

    hs->state = FP_HANDSHAKE_KEYEX_RECEIVED;
    hs->step_count++;
    return FP_OK;
}

fp_error_t fp_handshake_complete(fp_handshake_t* hs, uint8_t* session_key, uint32_t* key_len)
{
    if (!hs || !session_key || !key_len)
        return FP_ERR_INVALID_PARAM;

    if (hs->state < FP_HANDSHAKE_KEYEX_RECEIVED) {
        return FP_ERR_INVALID_STATE;
    }

    uint32_t key_size = 32;
    if (*key_len < key_size) {
        *key_len = key_size;
        return FP_ERR_BUF_TOO_SMALL;
    }

    memset(session_key, 0, key_size);

    for (uint32_t i = 0; i < key_size && i < hs->key_len; i++) {
        session_key[i] = hs->key_material[i] ^ (uint8_t)(hs->nonce[i % 8]);
    }

    for (uint32_t i = 1; i < key_size; i++) {
        session_key[i] ^= session_key[i - 1];
        session_key[i] = (session_key[i] << 1) | (session_key[i] >> 7);
    }

    *key_len = key_size;
    hs->state = FP_HANDSHAKE_COMPLETE;
    hs->verified = true;
    return FP_OK;
}

bool fp_handshake_is_complete(const fp_handshake_t* hs)
{
    return hs && hs->state == FP_HANDSHAKE_COMPLETE;
}

fp_error_t fp_handshake_process_step(fp_handshake_t* hs, const uint8_t* input,
                                      uint32_t input_len, uint8_t* output,
                                      uint32_t* output_len)
{
    if (!hs || !output || !output_len)
        return FP_ERR_INVALID_PARAM;

    fp_error_t err = FP_OK;

    switch (hs->state) {
    case FP_HANDSHAKE_INIT:
        if (!hs->initiated) {
            err = fp_handshake_parse_hello(hs, input, input_len);
            if (err == FP_OK) {
                err = fp_handshake_generate_auth(hs, output, output_len);
            }
        }
        break;

    case FP_HANDSHAKE_HELLO_SENT:
        if (!hs->initiated) {
            err = fp_handshake_parse_hello(hs, input, input_len);
        } else {
            err = fp_handshake_verify_auth(hs, input, input_len);
            if (err == FP_OK) {
                err = fp_handshake_generate_keyex(hs, output, output_len);
            }
        }
        break;

    case FP_HANDSHAKE_AUTH_SENT:
    case FP_HANDSHAKE_AUTH_RECEIVED:
        if (hs->initiated) {
            err = fp_handshake_parse_hello(hs, input, input_len);
        } else {
            err = fp_handshake_process_keyex(hs, input, input_len);
            if (err == FP_OK) {
                err = fp_handshake_generate_keyex(hs, output, output_len);
            }
        }
        break;

    case FP_HANDSHAKE_KEYEX_SENT:
        if (hs->initiated) {
            err = fp_handshake_process_keyex(hs, input, input_len);
            if (err == FP_OK) {
                err = fp_handshake_verify_auth(hs, input, input_len);
            }
        } else {
            err = fp_handshake_verify_auth(hs, input, input_len);
        }
        break;

    case FP_HANDSHAKE_KEYEX_RECEIVED:
        if (hs->initiated) {
            err = fp_handshake_generate_auth(hs, output, output_len);
        }
        break;

    default:
        err = FP_ERR_INVALID_STATE;
        break;
    }

    return err;
}
