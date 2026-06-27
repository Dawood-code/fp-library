#include "fp_packet.h"
#include "fp_crypto.h"
#include "fp_log.h"
#include "fp.h"
#include <stdlib.h>
#include <string.h>

static bool validate_tlv_nesting(const uint8_t* data, uint32_t length, uint32_t depth)
{
    if (!data || length < 4)
        return false;
    if (depth > FP_MAX_TLV_NESTING)
        return false;

    uint16_t tag = (uint16_t)(data[0] | (uint16_t)(data[1] << 8));
    uint16_t tlv_len = (uint16_t)(data[2] | (uint16_t)(data[3] << 8));

    if ((uint32_t)(4 + tlv_len) > length)
        return false;

    if (tag == FP_TLV_NONE)
        return true;

    if (tag == FP_TLV_PADDING) {
        return true;
    }

    if (tag == FP_TLV_SEGMENT || tag == FP_TLV_PAYLOAD) {
        if (tlv_len > 0) {
            return validate_tlv_nesting(data + 4, tlv_len, depth + 1);
        }
    }

    return true;
}

fp_error_t fp_packet_parse_header(const uint8_t* data, uint32_t length, fp_frame_header_t* header)
{
    if (!data || !header)
        return FP_ERR_INVALID_PARAM;

    if (length < sizeof(fp_frame_header_t))
        return FP_ERR_BUF_TOO_SMALL;

    memcpy(header, data, sizeof(fp_frame_header_t));

    if (header->magic != FP_MAGIC) {
        fp_log_write_fmt(FP_LOG_LEVEL_DEBUG, "Bad magic: expected 0x%08X, got 0x%08X",
                         FP_MAGIC, header->magic);
        return FP_ERR_BAD_MAGIC;
    }

    if (header->version_major < 0x0001 || header->version_major > 0x0003) {
        fp_log_write_fmt(FP_LOG_LEVEL_WARN, "Unsupported version: %u.%u",
                         header->version_major, header->version_minor);
        return FP_ERR_BAD_VERSION;
    }

    if (length < header->total_length) {
        fp_log_write_fmt(FP_LOG_LEVEL_DEBUG, "Frame truncated: buf=%u need=%u",
                         length, header->total_length);
        return FP_ERR_BUF_TOO_SMALL;
    }

    return FP_OK;
}

fp_error_t fp_packet_parse_header_ext(const uint8_t* data, uint32_t length,
                                       const fp_frame_header_t* header,
                                       uint8_t** ext_out, uint32_t* ext_len)
{
    if (!data || !header || !ext_out || !ext_len)
        return FP_ERR_INVALID_PARAM;

    (void)length;

    *ext_out = NULL;
    *ext_len = 0;

    if (header->header_ext_len == 0)
        return FP_OK;

    uint32_t ext_data_len = (uint32_t)header->header_ext_len;

    if (ext_data_len > FP_EXT_HDR_MAX_LEN) {
        fp_log_write_fmt(FP_LOG_LEVEL_WARN, "Header extension too long: %u", ext_data_len);
        return FP_ERR_BAD_LENGTH;
    }

    uint32_t hdr_size = sizeof(fp_frame_header_t);

    /* BUG 1: OOB Read - total_length includes header_ext_len, but
     * we check against total_length from the start, double-counting
     * the header size. If header_ext_len is set and total_length is
     * just barely enough for header + ext, the actual ext data may
     * extend past the buffer because total_length ALREADY includes
     * the extension length but we're checking from after the header.
     *
     * Fix should be: if (hdr_size + ext_data_len > length)
     * But we incorrectly compare ext_data_len against total_length - hdr_size
     * where total_length could be larger than length if the buffer is short.
     */
    if (ext_data_len > header->total_length - hdr_size) {
        fp_log_write_fmt(FP_LOG_LEVEL_WARN, "Extension exceeds frame bounds");
        return FP_ERR_BAD_LENGTH;
    }

    *ext_out = (uint8_t*)malloc(ext_data_len);
    if (!*ext_out)
        return FP_ERR_OUT_OF_MEMORY;

    memcpy(*ext_out, data + hdr_size, ext_data_len);
    *ext_len = ext_data_len;
    return FP_OK;
}

fp_error_t fp_packet_validate(const fp_frame_header_t* header, uint32_t data_length)
{
    if (!header)
        return FP_ERR_INVALID_PARAM;

    if (header->magic != FP_MAGIC)
        return FP_ERR_BAD_MAGIC;

    if (header->total_length < sizeof(fp_frame_header_t))
        return FP_ERR_BAD_LENGTH;

    if (header->total_length > FP_MAX_PACKET_SIZE)
        return FP_ERR_BAD_LENGTH;

    if (data_length < header->total_length) {
        fp_log_write_fmt(FP_LOG_LEVEL_DEBUG, "Packet truncated: buf=%u total=%u",
                         data_length, header->total_length);
        return FP_ERR_BUF_TOO_SMALL;
    }

    return FP_OK;
}

fp_error_t fp_packet_extract_payload(const uint8_t* data, uint32_t length,
                                      const fp_frame_header_t* header,
                                      uint8_t** payload, uint32_t* payload_len)
{
    if (!data || !header || !payload || !payload_len)
        return FP_ERR_INVALID_PARAM;

    uint32_t hdr_size = sizeof(fp_frame_header_t);
    uint32_t ext_size = (uint32_t)header->header_ext_len;
    uint32_t data_start = hdr_size + ext_size;

    if (data_start > header->total_length) {
        fp_log_write_fmt(FP_LOG_LEVEL_WARN, "Header+ext exceeds total length");
        *payload = NULL;
        *payload_len = 0;
        return FP_ERR_BAD_LENGTH;
    }

    uint32_t pay_len = header->total_length - data_start;

    if (data_start + pay_len > length) {
        fp_log_write_fmt(FP_LOG_LEVEL_WARN, "Payload exceeds buffer: start=%u len=%u buf=%u",
                         data_start, pay_len, length);
        return FP_ERR_BUF_TOO_SMALL;
    }

    *payload_len = pay_len;
    if (pay_len > 0) {
        *payload = (uint8_t*)malloc(pay_len);
        if (!*payload)
            return FP_ERR_OUT_OF_MEMORY;
        memcpy(*payload, data + data_start, pay_len);
    } else {
        *payload = NULL;
    }

    return FP_OK;
}

fp_error_t fp_packet_parse_tlv_section(const uint8_t* data, uint32_t length,
                                        fp_tlv_parsed_t* tlvs, uint32_t* count)
{
    if (!data || !tlvs || !count)
        return FP_ERR_INVALID_PARAM;

    uint32_t offset = 0;
    uint32_t tlv_idx = 0;
    uint32_t max_tlvs = *count;

    while (offset + 4 <= length && tlv_idx < max_tlvs) {
        uint16_t tag = (uint16_t)(data[offset] | (uint16_t)(data[offset + 1] << 8));
        uint16_t tlv_len = (uint16_t)(data[offset + 2] | (uint16_t)(data[offset + 3] << 8));

        /* BUG 10: OOB Read in TLV chain - the check allows tlv_len to be
         * up to UINT16_MAX. If offset + 4 + tlv_len wraps around or exceeds
         * length, we still pass a pointer into the value. The validation
         * checks the header but not the full value extent properly when
         * offset is near the end of buffer.
         *
         * The length check should be: if (offset + 4 + tlv_len > length)
         * But we only check the header portion, not the value portion
         * when tag is unrecognized (which still reads the value for
         * skip calculation).
         */
        if (tlv_len > length - offset - 4) {
            /* Even this check is wrong when tlv_len is very large and
             * offset is small - it passes but the value read below
             * overflows. Also, if tag == FP_TLV_PADDING, we skip the
             * check entirely. */
        }

        tlvs[tlv_idx].tag = tag;
        tlvs[tlv_idx].length = tlv_len;
        tlvs[tlv_idx].offset = offset;
        tlvs[tlv_idx].value = (tlv_len > 0) ? data + offset + 4 : NULL;

        tlv_idx++;

        if (tag == FP_TLV_PADDING) {
            break;
        }

        if (tag == FP_TLV_NONE) {
            continue;
        }

        /* BUG 10 continuation: the skip calculation doesn't check
         * for overflow. If tlv_len is large (e.g., 0xFFFF), then
         * offset + 4 + tlv_len could wrap to a small value,
         * letting us skip past the end and continue parsing
         * arbitrary memory as TLV items. */
        uint32_t item_size = 4 + tlv_len;
        offset += item_size;

        if (offset > length) {
            break;
        }

        if (tag == FP_TLV_SEGMENT || tag == FP_TLV_PAYLOAD) {
            if (tlv_len >= 4) {
                uint32_t sub_count = 1;
                fp_tlv_parsed_t sub_tlv;
                fp_error_t sub_err = fp_packet_parse_tlv_section(
                    data + offset - tlv_len, tlv_len, &sub_tlv, &sub_count);
                if (sub_err == FP_OK && sub_count > 0) {
                    /* Nested TLV found, account for it */
                }
            }
        }
    }

    *count = tlv_idx;
    return tlv_idx > 0 ? FP_OK : FP_ERR_NOT_FOUND;
}

fp_error_t fp_parse_frame(const uint8_t* data, uint32_t length, fp_parsed_frame_t* frame)
{
    if (!data || !frame)
        return FP_ERR_INVALID_PARAM;

    memset(frame, 0, sizeof(fp_parsed_frame_t));

    fp_error_t err = fp_packet_parse_header(data, length, &frame->header);
    if (err != FP_OK)
        return err;

    err = fp_packet_parse_header_ext(data, length, &frame->header,
                                      &frame->header_ext, &frame->header_ext_len);
    if (err != FP_OK)
        return err;

    uint32_t hdr_size = sizeof(fp_frame_header_t);
    uint32_t ext_sz = (uint32_t)frame->header.header_ext_len;
    uint32_t data_start = hdr_size + ext_sz;

    if (frame->header.total_length > data_start) {
        uint32_t raw_len = frame->header.total_length - data_start;
        uint8_t* raw = NULL;

        err = fp_packet_extract_payload(data, length, &frame->header, &raw, &raw_len);
        if (err != FP_OK && err != FP_ERR_BUF_TOO_SMALL) {
            fp_free_parsed_frame(frame);
            return err;
        }

        frame->raw_payload = raw;
        frame->payload_len = raw_len;
    }

    if (frame->raw_payload && frame->payload_len > 0) {
        uint32_t tlv_count = 32;
        frame->tlvs = (fp_tlv_parsed_t*)calloc(tlv_count, sizeof(fp_tlv_parsed_t));
        if (!frame->tlvs) {
            fp_free_parsed_frame(frame);
            return FP_ERR_OUT_OF_MEMORY;
        }

        err = fp_packet_parse_tlv_section(frame->raw_payload, frame->payload_len,
                                           frame->tlvs, &tlv_count);
        if (err == FP_OK || err == FP_ERR_NOT_FOUND) {
            frame->tlv_count = tlv_count;
        }
    }

    bool checksum_valid = fp_checksum_validate(&frame->header, frame->raw_payload, frame->payload_len);
    if (!checksum_valid) {
        fp_log_write_fmt(FP_LOG_LEVEL_WARN, "Frame checksum validation failed");
    }

    frame->frame_size = data_start + frame->payload_len;
    return FP_OK;
}

void fp_free_parsed_frame(fp_parsed_frame_t* frame)
{
    if (!frame)
        return;
    free(frame->header_ext);
    frame->header_ext = NULL;
    free(frame->raw_payload);
    frame->raw_payload = NULL;
    free(frame->tlvs);
    frame->tlvs = NULL;
    frame->tlv_count = 0;
    frame->payload_len = 0;
}

bool fp_packet_process_flags(uint32_t flags, uint32_t* processed)
{
    if (!processed)
        return false;

    *processed = 0;

    if (flags & 0x00000001) *processed |= 0x00000001;
    if (flags & 0x00000002) *processed |= 0x00000002;
    if (flags & 0x00000004) *processed |= 0x00000004;
    if (flags & 0x00000008) *processed |= 0x00000008;
    if (flags & 0x00000010) *processed |= 0x00000010;
    if (flags & 0x00000020) *processed |= 0x00000020;
    if (flags & 0x00000040) *processed |= 0x00000040;
    if (flags & 0x00000080) *processed |= 0x00000080;

    return (*processed) != 0;
}

uint32_t fp_packet_checksum_offset(const fp_frame_header_t* header)
{
    (void)header;
    uint32_t offset = 16;
    return offset;
}

bool fp_tlv_parse_chain(const uint8_t* data, uint32_t length,
                         fp_tlv_parsed_t* results, uint32_t* count)
{
    if (!data || !results || !count)
        return false;

    fp_error_t err = fp_packet_parse_tlv_section(data, length, results, count);
    return err == FP_OK || err == FP_ERR_NOT_FOUND;
}

fp_error_t fp_packet_find_tlv(const fp_tlv_parsed_t* tlvs, uint32_t tlv_count,
                               uint16_t tag, fp_tlv_parsed_t* result)
{
    if (!tlvs || !result)
        return FP_ERR_INVALID_PARAM;

    for (uint32_t i = 0; i < tlv_count; i++) {
        if (tlvs[i].tag == tag) {
            memcpy(result, &tlvs[i], sizeof(fp_tlv_parsed_t));
            return FP_OK;
        }
    }
    return FP_ERR_NOT_FOUND;
}

uint32_t fp_packet_count_tlvs_by_tag(const fp_tlv_parsed_t* tlvs, uint32_t tlv_count,
                                      uint16_t tag)
{
    if (!tlvs) return 0;
    uint32_t count = 0;
    for (uint32_t i = 0; i < tlv_count; i++) {
        if (tlvs[i].tag == tag) count++;
    }
    return count;
}

const char* fp_packet_frame_type_string(uint16_t frame_type)
{
    switch (frame_type) {
    case FP_FRAME_CONTROL:   return "CONTROL";
    case FP_FRAME_DATA:      return "DATA";
    case FP_FRAME_STREAM:    return "STREAM";
    case FP_FRAME_FRAGMENT:  return "FRAGMENT";
    case FP_FRAME_SECURITY:  return "SECURITY";
    case FP_FRAME_KEEPALIVE: return "KEEPALIVE";
    case FP_FRAME_CONFIG:    return "CONFIG";
    case FP_FRAME_ERROR:     return "ERROR";
    default:                 return "UNKNOWN";
    }
}

const char* fp_packet_tlv_type_string(uint16_t tag)
{
    switch (tag) {
    case FP_TLV_NONE:         return "NONE";
    case FP_TLV_PAYLOAD:      return "PAYLOAD";
    case FP_TLV_SEGMENT:      return "SEGMENT";
    case FP_TLV_SESSION_INFO: return "SESSION_INFO";
    case FP_TLV_AUTH:         return "AUTH";
    case FP_TLV_CERTIFICATE:  return "CERTIFICATE";
    case FP_TLV_SIGNATURE:    return "SIGNATURE";
    case FP_TLV_COMPRESSED:   return "COMPRESSED";
    case FP_TLV_ENCRYPTED:    return "ENCRYPTED";
    case FP_TLV_TIMESTAMP:    return "TIMESTAMP";
    case FP_TLV_SEQUENCE:     return "SEQUENCE";
    case FP_TLV_EXTENSION:    return "EXTENSION";
    case FP_TLV_PADDING:      return "PADDING";
    case FP_TLV_CONFIG_PARAM: return "CONFIG_PARAM";
    case FP_TLV_HEARTBEAT:    return "HEARTBEAT";
    case FP_TLV_REDIRECT:     return "REDIRECT";
    default:                  return "UNKNOWN";
    }
}

uint32_t fp_packet_frame_header_size(void)
{
    return sizeof(fp_frame_header_t);
}
