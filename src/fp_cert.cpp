#include "fp_cert.h"
#include "fp.h"
#include "fp_crypto.h"
#include "fp_log.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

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

static bool der_read_utctime(const uint8_t* data, uint32_t length,
                              uint32_t* offset, uint32_t* value_len)
{
    if (*offset >= length) return false;
    uint8_t tag = data[*offset];
    if (tag != 0x17 && tag != 0x18) return false;
    (*offset)++;
    if (*offset >= length) return false;
    *value_len = der_read_length(data, length, offset);
    if (*offset + *value_len > length) return false;
    return true;
}

static uint32_t der_parse_time(const uint8_t* data, uint32_t len)
{
    if (len < 10) return 0;
    char buf[32];
    uint32_t i;
    for (i = 0; i < len && i < sizeof(buf) - 1; i++)
        buf[i] = (char)data[i];
    buf[i] = '\0';

    int year, month, day, hour, min, sec;
    if (len >= 15) {
        sscanf(buf, "%4d%2d%2d%2d%2d%2d", &year, &month, &day, &hour, &min, &sec);
    } else if (len >= 13) {
        sscanf(buf, "%2d%2d%2d%2d%2d%2d", &year, &month, &day, &hour, &min, &sec);
        year += (year >= 50) ? 1900 : 2000;
    } else {
        return 0;
    }
    uint32_t ts = (uint32_t)(year - 1970) * 31536000 +
                  (uint32_t)month * 2592000 +
                  (uint32_t)day * 86400 +
                  (uint32_t)hour * 3600 +
                  (uint32_t)min * 60 +
                  (uint32_t)sec;
    return ts;
}

static void der_extract_name(const uint8_t* data, uint32_t length,
                              char* out, uint32_t out_size)
{
    uint32_t off = 0;
    uint32_t pos = 0;
    out[0] = '\0';

    while (off < length && pos < out_size - 1) {
        uint32_t tag, vlen;
        if (!der_read_tag(data, length, &off, &tag, &vlen))
            break;
        if (off + vlen > length)
            break;

        if (tag == 0x31) {
            uint32_t soff = 0;
            while (soff < vlen && pos < out_size - 1) {
                uint32_t stag, svlen;
                if (!der_read_tag(data + off, vlen, &soff, &stag, &svlen))
                    break;
                if (soff + svlen > vlen)
                    break;

                if (stag == 0x30) {
                    uint32_t aoff = 0;
                    while (aoff < svlen) {
                        uint32_t atag, avlen;
                        if (!der_read_tag(data + off + soff - svlen + aoff,
                                          svlen - aoff, &aoff, &atag, &avlen))
                            break;
                        if (aoff + avlen > svlen)
                            break;

                        if (atag == 0x0C || atag == 0x13 ||
                            atag == 0x16 || atag == 0x14) {
                            uint32_t copy = avlen;
                            if (pos + copy + 1 > out_size - 1)
                                copy = out_size - 1 - pos;
                            if (copy > 0) {
                                if (pos > 0) { out[pos++] = '/'; copy--; }
                                memcpy(out + pos, data + off + soff - svlen + aoff, copy);
                                pos += copy;
                                out[pos] = '\0';
                            }
                        }
                        aoff += avlen;
                    }
                }
                soff += svlen;
            }
        }
        off += vlen;
    }
    out[pos] = '\0';
}

static fp_error_t parse_tbs_certificate(const uint8_t* data, uint32_t length,
                                          fp_certificate_t* cert)
{
    uint32_t offset = 0;
    int field_index = 0;
    bool version_parsed = false;

    while (offset < length) {
        uint32_t tag, value_len;
        if (!der_read_tag(data, length, &offset, &tag, &value_len))
            break;

        if (offset + value_len > length)
            break;

        if (tag == 0xA0) {
            version_parsed = true;
            uint32_t voff = 0;
            uint32_t vtag, vvlen;
            if (der_read_tag(data + offset, value_len, &voff, &vtag, &vvlen)) {
                if (vtag == 0x02 && vvlen <= 4 && voff + vvlen <= value_len) {
                    uint32_t ver = 0;
                    for (uint32_t vi = 0; vi < vvlen; vi++)
                        ver = (ver << 8) | data[offset + voff + vi];
                    cert->version = (int)(ver + 1);
                }
            }
            field_index++;
        } else if (tag == 0x02 && !version_parsed) {
            if (value_len <= FP_CERT_MAX_SERIAL_LEN) {
                memset(cert->serial, 0, FP_CERT_MAX_SERIAL_LEN);
                memcpy(cert->serial + (FP_CERT_MAX_SERIAL_LEN - value_len),
                       data + offset, value_len);
                cert->serial_len = value_len;
            }
            field_index++;
        } else if (tag == 0x02) {
            field_index++;
        } else if (tag == 0x30) {
            field_index++;
            if (field_index == 3) {
                der_extract_name(data + offset, value_len,
                                 cert->issuer, FP_CERT_MAX_ISSUER_LEN);
            } else if (field_index == 4) {
                uint32_t voff = 0;
                uint32_t vl1, vl2;
                uint32_t ts1 = 0, ts2 = 0;
                if (der_read_utctime(data + offset, value_len, &voff, &vl1)) {
                    ts1 = der_parse_time(data + offset + voff, vl1);
                    voff += vl1;
                }
                if (der_read_utctime(data + offset, value_len, &voff, &vl2)) {
                    ts2 = der_parse_time(data + offset + voff, vl2);
                }
                if (ts1 > 0 && ts2 > 0) {
                    cert->valid_from = ts1 < ts2 ? ts1 : ts2;
                    cert->valid_to = ts1 > ts2 ? ts1 : ts2;
                }
            } else if (field_index == 5) {
                der_extract_name(data + offset, value_len,
                                 cert->subject, FP_CERT_MAX_SUBJECT_LEN);
            }
        } else {
            field_index++;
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

    cert->valid_from = 0;
    cert->valid_to = 0x7FFFFFFF;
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
