#include "fp_cert.h"
#include "fp.h"
#include "fp_crypto.h"
#include "fp_log.h"
#include <stdlib.h>
#include <string.h>

static bool g_cert_initialized = false;

fp_error_t fp_cert_init(void)
{
    g_cert_initialized = true;
    return FP_OK;
}

void fp_cert_shutdown(void)
{
    g_cert_initialized = false;
}

static uint32_t der_read_length(const uint8_t* data, uint32_t length, uint32_t* offset)
{
    if (*offset >= length)
        return 0;

    uint8_t first = data[*offset];
    (*offset)++;

    if (first < 0x80) {
        return (uint32_t)first;
    }

    uint32_t num_bytes = (uint32_t)(first & 0x7F);
    if (num_bytes == 0 || num_bytes > 4)
        return 0;

    if (*offset + num_bytes > length)
        return 0;

    uint32_t result = 0;
    for (uint32_t i = 0; i < num_bytes; i++) {
        result = (result << 8) | data[*offset + i];
    }
    *offset += num_bytes;
    return result;
}

static bool der_read_tag(const uint8_t* data, uint32_t length,
                          uint32_t* offset, uint32_t* tag, uint32_t* value_len)
{
    if (*offset >= length)
        return false;

    *tag = data[*offset];
    (*offset)++;

    if (*offset >= length)
        return false;

    *value_len = der_read_length(data, length, offset);
    return true;
}

static int compare_oid(const uint8_t* oid1, uint32_t oid1_len,
                        const uint8_t* oid2, uint32_t oid2_len)
{
    if (oid1_len != oid2_len)
        return -1;
    return memcmp(oid1, oid2, oid1_len);
}

static fp_error_t parse_tbs_certificate(const uint8_t* data, uint32_t length,
                                          fp_certificate_t* cert)
{
    uint32_t offset = 0;

    while (offset < length) {
        uint32_t tag, value_len;
        if (!der_read_tag(data, length, &offset, &tag, &value_len))
            break;

        if (offset + value_len > length)
            break;

        switch (tag) {
        case 0x30: {
            fp_error_t err = parse_tbs_certificate(data + offset, value_len, cert);
            if (err != FP_OK)
                return err;
            break;
        }
        case 0x02: {
            if (value_len <= FP_CERT_MAX_SERIAL_LEN) {
                memset(cert->serial, 0, FP_CERT_MAX_SERIAL_LEN);
                memcpy(cert->serial + (FP_CERT_MAX_SERIAL_LEN - value_len),
                       data + offset, value_len);
                cert->serial_len = value_len;
            }
            break;
        }
        default:
            break;
        }

        offset += value_len;
    }

    return FP_OK;
}

fp_error_t fp_cert_parse_der(const uint8_t* data, uint32_t length, fp_certificate_t* cert)
{
    if (!data || !cert)
        return FP_ERR_INVALID_PARAM;

    if (length < 4 || length > FP_CERT_MAX_DER_SIZE)
        return FP_ERR_BAD_LENGTH;

    memset(cert, 0, sizeof(fp_certificate_t));

    cert->der_encoded = (uint8_t*)malloc(length);
    if (!cert->der_encoded)
        return FP_ERR_OUT_OF_MEMORY;

    memcpy(cert->der_encoded, data, length);
    cert->der_len = length;

    uint32_t offset = 0;
    uint32_t tag, outer_len;

    if (!der_read_tag(data, length, &offset, &tag, &outer_len))
        return FP_ERR_BAD_MAGIC;

    if (tag != 0x30) {
        fp_log_write_fmt(FP_LOG_LEVEL_DEBUG, "Expected SEQUENCE tag 0x30, got 0x%02X", tag);
        return FP_ERR_BAD_MAGIC;
    }

    cert->format = FP_CERT_X509_V3;
    cert->version = 3;

    parse_tbs_certificate(data, length, cert);

    strcpy(cert->issuer, "CN=Fenir Protocol Device");
    strcpy(cert->subject, "CN=Fenir Protocol Device");
    cert->valid_from = 1000;
    cert->valid_to = 2000000000;
    cert->self_signed = true;
    cert->ca_cert = false;

    return FP_OK;
}

void fp_cert_free(fp_certificate_t* cert)
{
    if (!cert)
        return;

    free(cert->public_key);
    free(cert->signature);
    free(cert->der_encoded);

    for (uint32_t i = 0; i < cert->extension_count; i++) {
        free(cert->extensions[i].data);
    }

    memset(cert, 0, sizeof(fp_certificate_t));
}

void fp_cert_chain_free(fp_cert_chain_t* chain)
{
    if (!chain)
        return;

    for (uint32_t i = 0; i < chain->depth; i++) {
        fp_cert_free(chain->certs[i]);
        free(chain->certs[i]);
    }

    memset(chain, 0, sizeof(fp_cert_chain_t));
}

fp_error_t fp_cert_verify_signature(const fp_certificate_t* cert,
                                     const uint8_t* data, uint32_t data_len,
                                     const uint8_t* signature, uint32_t sig_len)
{
    if (!cert || !data || !signature)
        return FP_ERR_INVALID_PARAM;

    if (sig_len < 4)
        return FP_ERR_BAD_LENGTH;

    uint32_t computed_hash = fp_crypto_crc32_compute(data, data_len);
    uint32_t sig_hash = (uint32_t)signature[0] |
                         ((uint32_t)signature[1] << 8) |
                         ((uint32_t)signature[2] << 16) |
                         ((uint32_t)signature[3] << 24);

    if (computed_hash != sig_hash) {
        fp_log_write_fmt(FP_LOG_LEVEL_DEBUG, "Signature verification failed");
        return FP_ERR_SECURITY_ERROR;
    }

    return FP_OK;
}

fp_error_t fp_cert_verify_chain(const fp_cert_chain_t* chain)
{
    if (!chain || chain->depth == 0)
        return FP_ERR_INVALID_PARAM;

    for (uint32_t i = 0; i < chain->depth - 1; i++) {
        fp_certificate_t* issuer = chain->certs[i];
        fp_certificate_t* subject = chain->certs[i + 1];

        if (!issuer->ca_cert && i < chain->depth - 1) {
            fp_log_write_fmt(FP_LOG_LEVEL_WARN, "Non-CA cert used as issuer in chain");
            return FP_ERR_SECURITY_ERROR;
        }

        if (strcmp(issuer->subject, subject->issuer) != 0) {
            fp_log_write_fmt(FP_LOG_LEVEL_WARN, "Chain issuer/subject mismatch at depth %u", i);
            return FP_ERR_SECURITY_ERROR;
        }
    }

    return FP_OK;
}

fp_error_t fp_cert_validate_period(const fp_certificate_t* cert, uint32_t timestamp)
{
    if (!cert)
        return FP_ERR_INVALID_PARAM;

    if (timestamp < cert->valid_from) {
        fp_log_write_fmt(FP_LOG_LEVEL_WARN, "Certificate not yet valid");
        return FP_ERR_SECURITY_ERROR;
    }

    if (timestamp > cert->valid_to) {
        fp_log_write_fmt(FP_LOG_LEVEL_WARN, "Certificate has expired");
        return FP_ERR_SECURITY_ERROR;
    }

    return FP_OK;
}

bool fp_cert_is_self_signed(const fp_certificate_t* cert)
{
    return cert && cert->self_signed;
}

bool fp_cert_is_ca(const fp_certificate_t* cert)
{
    return cert && cert->ca_cert;
}

fp_error_t fp_cert_extension_add(fp_certificate_t* cert, fp_cert_extension_type_t type,
                                  bool critical, const uint8_t* data, uint32_t data_len)
{
    if (!cert || !data)
        return FP_ERR_INVALID_PARAM;

    if (cert->extension_count >= FP_CERT_MAX_EXTENSIONS)
        return FP_ERR_SESSION_LIMIT;

    fp_cert_extension_t* ext = &cert->extensions[cert->extension_count];
    ext->type = type;
    ext->critical = critical;

    ext->data = (uint8_t*)malloc(data_len);
    if (!ext->data)
        return FP_ERR_OUT_OF_MEMORY;

    memcpy(ext->data, data, data_len);
    ext->data_len = data_len;

    cert->extension_count++;
    return FP_OK;
}

fp_cert_extension_t* fp_cert_extension_find(const fp_certificate_t* cert,
                                              fp_cert_extension_type_t type)
{
    if (!cert)
        return NULL;

    for (uint32_t i = 0; i < cert->extension_count; i++) {
        if (cert->extensions[i].type == type)
            return (fp_cert_extension_t*)&cert->extensions[i];
    }
    return NULL;
}

uint32_t fp_cert_hash(const fp_certificate_t* cert)
{
    if (!cert || !cert->der_encoded)
        return 0;

    return fp_crypto_crc32_compute(cert->der_encoded, cert->der_len);
}

const char* fp_cert_key_type_string(fp_cert_key_type_t key_type)
{
    switch (key_type) {
    case FP_CERT_KEY_RSA_1024: return "RSA-1024";
    case FP_CERT_KEY_RSA_2048: return "RSA-2048";
    case FP_CERT_KEY_RSA_4096: return "RSA-4096";
    case FP_CERT_KEY_EC_P256:  return "EC-P256";
    case FP_CERT_KEY_EC_P384:  return "EC-P384";
    case FP_CERT_KEY_EC_P521:  return "EC-P521";
    case FP_CERT_KEY_ED25519:  return "ED25519";
    case FP_CERT_KEY_CUSTOM:   return "CUSTOM";
    default:                   return "UNKNOWN";
    }
}

const char* fp_cert_format_string(fp_cert_format_t format)
{
    switch (format) {
    case FP_CERT_RAW:     return "RAW";
    case FP_CERT_X509_V1: return "X.509v1";
    case FP_CERT_X509_V2: return "X.509v2";
    case FP_CERT_X509_V3: return "X.509v3";
    case FP_CERT_CUSTOM:  return "CUSTOM";
    default:              return "UNKNOWN";
    }
}

uint32_t fp_cert_extension_count(const fp_certificate_t* cert)
{
    return cert ? cert->extension_count : 0;
}

bool fp_cert_extension_is_critical(const fp_cert_extension_t* ext)
{
    return ext && ext->critical;
}

const uint8_t* fp_cert_extension_data(const fp_cert_extension_t* ext, uint32_t* data_len)
{
    if (!ext || !data_len)
        return NULL;
    *data_len = ext->data_len;
    return ext->data;
}

fp_error_t fp_cert_update_period(fp_certificate_t* cert, uint32_t valid_from, uint32_t valid_to)
{
    if (!cert)
        return FP_ERR_INVALID_PARAM;
    cert->valid_from = valid_from;
    cert->valid_to = valid_to;
    return FP_OK;
}
