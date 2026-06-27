#ifndef FP_CERT_H
#define FP_CERT_H

#include "fp_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FP_CERT_MAX_DER_SIZE 4096
#define FP_CERT_MAX_CHAIN_DEPTH 8
#define FP_CERT_MAX_SERIAL_LEN 32
#define FP_CERT_MAX_ISSUER_LEN 256
#define FP_CERT_MAX_SUBJECT_LEN 256
#define FP_CERT_SIGNATURE_LEN 256
#define FP_CERT_MAX_EXTENSIONS 16

typedef enum {
    FP_CERT_RAW,
    FP_CERT_X509_V1,
    FP_CERT_X509_V2,
    FP_CERT_X509_V3,
    FP_CERT_CUSTOM
} fp_cert_format_t;

typedef enum {
    FP_CERT_KEY_RSA_1024,
    FP_CERT_KEY_RSA_2048,
    FP_CERT_KEY_RSA_4096,
    FP_CERT_KEY_EC_P256,
    FP_CERT_KEY_EC_P384,
    FP_CERT_KEY_EC_P521,
    FP_CERT_KEY_ED25519,
    FP_CERT_KEY_CUSTOM
} fp_cert_key_type_t;

typedef enum {
    FP_CERT_EXT_BASIC_CONSTRAINTS = 1,
    FP_CERT_EXT_KEY_USAGE = 2,
    FP_CERT_EXT_EXTENDED_KEY_USAGE = 3,
    FP_CERT_EXT_SUBJECT_ALT_NAME = 4,
    FP_CERT_EXT_ISSUER_ALT_NAME = 5,
    FP_CERT_EXT_CRL_DISTRIBUTION = 6,
    FP_CERT_EXT_AUTHORITY_INFO = 7,
    FP_CERT_EXT_CERT_POLICIES = 8,
    FP_CERT_EXT_NAME_CONSTRAINTS = 9
} fp_cert_extension_type_t;

typedef struct {
    fp_cert_extension_type_t type;
    bool critical;
    uint8_t* data;
    uint32_t data_len;
    uint8_t oid[16];
    uint32_t oid_len;
} fp_cert_extension_t;

typedef struct {
    fp_cert_format_t format;
    fp_cert_key_type_t key_type;
    uint8_t serial[FP_CERT_MAX_SERIAL_LEN];
    uint32_t serial_len;
    char issuer[FP_CERT_MAX_ISSUER_LEN];
    char subject[FP_CERT_MAX_SUBJECT_LEN];
    uint32_t valid_from;
    uint32_t valid_to;
    uint8_t* public_key;
    uint32_t public_key_len;
    uint8_t* signature;
    uint32_t signature_len;
    uint8_t* der_encoded;
    uint32_t der_len;
    fp_cert_extension_t extensions[FP_CERT_MAX_EXTENSIONS];
    uint32_t extension_count;
    uint32_t flags;
    uint32_t version;
    bool self_signed;
    bool ca_cert;
} fp_certificate_t;

typedef struct {
    fp_certificate_t* certs[FP_CERT_MAX_CHAIN_DEPTH];
    uint32_t depth;
    uint32_t flags;
} fp_cert_chain_t;

fp_error_t fp_cert_init(void);
void fp_cert_shutdown(void);

fp_error_t fp_cert_parse_der(const uint8_t* data, uint32_t length, fp_certificate_t* cert);
void fp_cert_free(fp_certificate_t* cert);
void fp_cert_chain_free(fp_cert_chain_t* chain);

fp_error_t fp_cert_verify_signature(const fp_certificate_t* cert,
                                     const uint8_t* data, uint32_t data_len,
                                     const uint8_t* signature, uint32_t sig_len);
fp_error_t fp_cert_verify_chain(const fp_cert_chain_t* chain);
fp_error_t fp_cert_validate_period(const fp_certificate_t* cert, uint32_t timestamp);

bool fp_cert_is_self_signed(const fp_certificate_t* cert);
bool fp_cert_is_ca(const fp_certificate_t* cert);

fp_error_t fp_cert_extension_add(fp_certificate_t* cert, fp_cert_extension_type_t type,
                                  bool critical, const uint8_t* data, uint32_t data_len);
fp_cert_extension_t* fp_cert_extension_find(const fp_certificate_t* cert,
                                              fp_cert_extension_type_t type);

uint32_t fp_cert_hash(const fp_certificate_t* cert);
const char* fp_cert_key_type_string(fp_cert_key_type_t key_type);
const char* fp_cert_format_string(fp_cert_format_t format);

uint32_t fp_cert_extension_count(const fp_certificate_t* cert);
bool fp_cert_extension_is_critical(const fp_cert_extension_t* ext);
const uint8_t* fp_cert_extension_data(const fp_cert_extension_t* ext, uint32_t* data_len);
fp_error_t fp_cert_update_period(fp_certificate_t* cert, uint32_t valid_from, uint32_t valid_to);

#ifdef __cplusplus
}
#endif

#endif
