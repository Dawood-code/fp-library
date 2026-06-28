#ifndef FP_TRANSPORT_H
#define FP_TRANSPORT_H

#include "fp_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FP_TRANSPORT_MTU              1500
#define FP_TRANSPORT_MAX_PACKET_SIZE  65535
#define FP_TRANSPORT_DEFAULT_WINDOW   8192
#define FP_TRANSPORT_MAX_WINDOW       32768
#define FP_TRANSPORT_HEADER_SIZE      8
#define FP_TRANSPORT_ACK_TIMEOUT      500
#define FP_TRANSPORT_RETRY_LIMIT      5
#define FP_TRANSPORT_SEQ_MODULUS      0x10000

typedef enum {
    FP_TRANSPORT_IDLE,
    FP_TRANSPORT_CONNECTING,
    FP_TRANSPORT_ESTABLISHED,
    FP_TRANSPORT_CLOSING,
    FP_TRANSPORT_CLOSED
} fp_transport_state_t;

typedef enum {
    FP_TRANSPORT_FLAG_NONE    = 0x00,
    FP_TRANSPORT_FLAG_ACK     = 0x01,
    FP_TRANSPORT_FLAG_SYN     = 0x02,
    FP_TRANSPORT_FLAG_FIN     = 0x04,
    FP_TRANSPORT_FLAG_RST     = 0x08,
    FP_TRANSPORT_FLAG_URG     = 0x10,
    FP_TRANSPORT_FLAG_ECN     = 0x20,
    FP_TRANSPORT_FLAG_CWR     = 0x40
} fp_transport_flag_t;

typedef struct __attribute__((packed)) {
    uint16_t source_port;
    uint16_t dest_port;
    uint16_t sequence;
    uint16_t ack_number;
    uint8_t  flags;
    uint8_t  window_scale;
    uint16_t checksum;
} fp_transport_header_t;

typedef struct {
    uint32_t seq_num;
    uint32_t ack_num;
    uint8_t* data;
    uint32_t data_len;
    uint32_t timestamp;
    uint32_t retry_count;
    bool     retransmit;
} fp_transport_segment_t;

typedef struct {
    fp_transport_state_t state;
    uint16_t source_port;
    uint16_t dest_port;
    uint16_t send_seq;
    uint16_t recv_seq;
    uint16_t send_window;
    uint16_t recv_window;
    uint32_t rtt_estimate;
    uint32_t timeout;
    uint32_t retry_count;
    uint8_t* reassembly_buf;
    uint32_t reassembly_len;
    uint32_t reassembly_cap;
    uint8_t  flags;
} fp_transport_connection_t;

fp_error_t fp_transport_init(void);
void fp_transport_shutdown(void);

fp_error_t fp_transport_connection_init(fp_transport_connection_t* conn,
                                          uint16_t src_port, uint16_t dst_port);
void fp_transport_connection_reset(fp_transport_connection_t* conn);

fp_error_t fp_transport_send_segment(fp_transport_connection_t* conn,
                                       const uint8_t* data, uint32_t length,
                                       uint8_t flags, uint8_t* output, uint32_t* output_len);
fp_error_t fp_transport_receive_segment(fp_transport_connection_t* conn,
                                          const uint8_t* segment, uint32_t seg_len);

fp_error_t fp_transport_build_packet(const fp_transport_connection_t* conn,
                                       const uint8_t* payload, uint32_t payload_len,
                                       uint8_t flags, uint8_t* output, uint32_t* output_len);
fp_error_t fp_transport_parse_packet(fp_transport_connection_t* conn,
                                       const uint8_t* packet, uint32_t packet_len,
                                       uint8_t* payload_out, uint32_t* payload_len);

uint32_t fp_transport_compute_checksum(const uint8_t* data, uint32_t length);
bool fp_transport_validate_checksum(const fp_transport_header_t* hdr,
                                      const uint8_t* payload, uint32_t payload_len);

bool fp_transport_is_established(const fp_transport_connection_t* conn);
bool fp_transport_is_closed(const fp_transport_connection_t* conn);
void fp_transport_close(fp_transport_connection_t* conn);

const char* fp_transport_state_string(fp_transport_state_t state);

typedef struct {
    uint32_t sequence;
    uint32_t length;
    uint8_t* data;
} fp_transport_buf_segment_t;

typedef struct {
    fp_transport_buf_segment_t* segments;
    uint32_t capacity;
    uint32_t count;
    uint32_t head;
    uint32_t total_bytes;
} fp_transport_segment_buffer_t;

fp_error_t fp_transport_segment_buffer_init(fp_transport_segment_buffer_t* buf,
                                              uint32_t capacity);
void fp_transport_segment_buffer_free(fp_transport_segment_buffer_t* buf);
fp_error_t fp_transport_segment_buffer_push(fp_transport_segment_buffer_t* buf,
                                              uint32_t seq, const uint8_t* data,
                                              uint32_t length);
fp_error_t fp_transport_segment_buffer_pop(fp_transport_segment_buffer_t* buf,
                                             uint8_t* output, uint32_t* output_len);
uint32_t fp_transport_segment_buffer_available(const fp_transport_segment_buffer_t* buf);
uint32_t fp_transport_segment_buffer_bytes(const fp_transport_segment_buffer_t* buf);
bool fp_transport_segment_buffer_full(const fp_transport_segment_buffer_t* buf);
bool fp_transport_segment_buffer_empty(const fp_transport_segment_buffer_t* buf);

typedef struct {
    uint32_t sequence;
    uint32_t length;
    uint32_t timestamp;
    uint32_t retries;
    uint8_t* data;
} fp_transport_retransmit_entry_t;

typedef struct {
    fp_transport_retransmit_entry_t* entries;
    uint32_t max_entries;
    uint32_t count;
    uint32_t base_seq;
} fp_transport_retransmit_t;

fp_error_t fp_transport_retransmit_init(fp_transport_retransmit_t* rt,
                                          uint32_t max_entries);
void fp_transport_retransmit_free(fp_transport_retransmit_t* rt);
fp_error_t fp_transport_retransmit_add(fp_transport_retransmit_t* rt,
                                         uint32_t seq, const uint8_t* data,
                                         uint32_t length, uint32_t timestamp);
fp_error_t fp_transport_retransmit_ack(fp_transport_retransmit_t* rt, uint32_t seq);
uint32_t fp_transport_retransmit_pending(const fp_transport_retransmit_t* rt);
fp_error_t fp_transport_retransmit_get(fp_transport_retransmit_t* rt,
                                         uint32_t index, uint32_t* seq_out,
                                         const uint8_t** data_out, uint32_t* len_out);

void fp_transport_log_connection_state(const fp_transport_connection_t* conn);
bool fp_transport_sequence_in_window(uint16_t seq, uint16_t expected, uint16_t window);
uint16_t fp_transport_next_sequence(uint16_t seq);
uint32_t fp_transport_sequence_distance(uint16_t from, uint16_t to);

#ifdef __cplusplus
}
#endif

#endif
