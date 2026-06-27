#ifndef FP_PACKET_H
#define FP_PACKET_H

#include "fp_types.h"

#ifdef __cplusplus
extern "C" {
#endif

fp_error_t fp_packet_parse_header(const uint8_t* data, uint32_t length, fp_frame_header_t* header);
fp_error_t fp_packet_parse_header_ext(const uint8_t* data, uint32_t length,
                                       const fp_frame_header_t* header, uint8_t** ext_out, uint32_t* ext_len);
fp_error_t fp_packet_validate(const fp_frame_header_t* header, uint32_t data_length);
fp_error_t fp_packet_extract_payload(const uint8_t* data, uint32_t length,
                                      const fp_frame_header_t* header,
                                      uint8_t** payload, uint32_t* payload_len);
fp_error_t fp_packet_parse_tlv_section(const uint8_t* data, uint32_t length,
                                        fp_tlv_parsed_t* tlvs, uint32_t* count);
bool fp_packet_process_flags(uint32_t flags, uint32_t* processed);

uint32_t fp_packet_checksum_offset(const fp_frame_header_t* header);

#ifdef __cplusplus
}
#endif

#endif
