#ifndef FP_HANDSHAKE_H
#define FP_HANDSHAKE_H

#include "fp_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FP_HANDSHAKE_VERSION 1
#define FP_HANDSHAKE_MAX_STEPS 8
#define FP_HANDSHAKE_TIMEOUT 15000
#define FP_HANDSHAKE_NONCE_SIZE 32
#define FP_HANDSHAKE_CERT_MAX 2048

typedef enum {
    FP_HANDSHAKE_INIT,
    FP_HANDSHAKE_HELLO_SENT,
    FP_HANDSHAKE_HELLO_RECEIVED,
    FP_HANDSHAKE_AUTH_SENT,
    FP_HANDSHAKE_AUTH_RECEIVED,
    FP_HANDSHAKE_KEYEX_SENT,
    FP_HANDSHAKE_KEYEX_RECEIVED,
    FP_HANDSHAKE_VERIFY_SENT,
    FP_HANDSHAKE_VERIFY_RECEIVED,
    FP_HANDSHAKE_COMPLETE,
    FP_HANDSHAKE_FAILED
} fp_handshake_state_t;

typedef enum {
    FP_AUTH_NONE,
    FP_AUTH_PSK,
    FP_AUTH_CERTIFICATE,
    FP_AUTH_TOKEN,
    FP_AUTH_MUTUAL
} fp_auth_method_t;

typedef enum {
    FP_KEYEX_DH,
    FP_KEYEX_ECDH,
    FP_KEYEX_RSA,
    FP_KEYEX_PSK
} fp_keyex_method_t;

typedef struct {
    uint32_t version;
    fp_auth_method_t auth_method;
    fp_keyex_method_t keyex_method;
    fp_compression_algo_t compression;
    fp_cipher_algo_t cipher;
    uint32_t flags;
    uint32_t nonce[8];
    uint8_t* certificate;
    uint32_t cert_len;
    uint8_t* auth_data;
    uint32_t auth_len;
    uint8_t* key_material;
    uint32_t key_len;
    uint32_t step_count;
    fp_handshake_state_t state;
    uint32_t session_id;
    uint32_t timeout;
    uint32_t retry_count;
    bool initiated;
    bool verified;
} fp_handshake_t;

fp_error_t fp_handshake_init(fp_handshake_t* hs, uint32_t session_id, bool initiator);
void fp_handshake_reset(fp_handshake_t* hs);
fp_error_t fp_handshake_process_step(fp_handshake_t* hs, const uint8_t* input,
                                      uint32_t input_len, uint8_t* output,
                                      uint32_t* output_len);
fp_error_t fp_handshake_generate_hello(fp_handshake_t* hs, uint8_t* out, uint32_t* out_len);
fp_error_t fp_handshake_parse_hello(fp_handshake_t* hs, const uint8_t* data, uint32_t length);
fp_error_t fp_handshake_generate_auth(fp_handshake_t* hs, uint8_t* out, uint32_t* out_len);
fp_error_t fp_handshake_verify_auth(fp_handshake_t* hs, const uint8_t* data, uint32_t length);
fp_error_t fp_handshake_generate_keyex(fp_handshake_t* hs, uint8_t* out, uint32_t* out_len);
fp_error_t fp_handshake_process_keyex(fp_handshake_t* hs, const uint8_t* data, uint32_t length);
fp_error_t fp_handshake_complete(fp_handshake_t* hs, uint8_t* session_key, uint32_t* key_len);
bool fp_handshake_is_complete(const fp_handshake_t* hs);

fp_error_t fp_handshake_derive_session_keys(const fp_handshake_t* hs,
                                             uint8_t* enc_key, uint32_t* enc_key_len,
                                             uint8_t* mac_key, uint32_t* mac_key_len,
                                             uint8_t* iv, uint32_t* iv_len);
fp_error_t fp_handshake_serialize_state(const fp_handshake_t* hs,
                                         uint8_t* out, uint32_t* out_len);
fp_error_t fp_handshake_deserialize_state(fp_handshake_t* hs,
                                           const uint8_t* data, uint32_t length);
bool fp_handshake_needs_retry(const fp_handshake_t* hs);
void fp_handshake_increment_retry(fp_handshake_t* hs);

uint32_t fp_handshake_get_step(const fp_handshake_t* hs);
fp_handshake_state_t fp_handshake_get_state(const fp_handshake_t* hs);
bool fp_handshake_is_verified(const fp_handshake_t* hs);
const char* fp_handshake_state_string(fp_handshake_state_t state);

#ifdef __cplusplus
}
#endif

#endif
