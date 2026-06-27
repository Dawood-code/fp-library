#ifndef FP_TYPES_H
#define FP_TYPES_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FP_MAGIC              0x4E495246
#define FP_VERSION_MAJOR      1
#define FP_VERSION_MINOR      3
#define FP_MAX_PACKET_SIZE    65536
#define FP_MAX_SESSIONS       1024
#define FP_MAX_FRAGMENTS      256
#define FP_MAX_STREAM_CHUNKS  512
#define FP_MAX_TLV_NESTING    32
#define FP_HEADER_SIZE        32
#define FP_HEADER_EXT_VERSION 3
#define FP_HEADER_SIZE_V3     40
#define FP_TLV_HEADER_SIZE    4
#define FP_DECODER_TABLE_SIZE 256
#define FP_LOG_BUF_SIZE       4096
#define FP_HASH_TABLE_SIZE    2048
#define FP_MAX_PAYLOAD_CHAIN  64
#define FP_KEEPALIVE_INTERVAL 30000
#define FP_SESSION_TIMEOUT    120000
#define FP_FRAGMENT_TIMEOUT   10000
#define FP_ASYNC_QUEUE_DEPTH  128
#define FP_COMPRESSION_THRESHOLD 256
#define FP_EXT_HDR_MAX_LEN    255

typedef enum {
    FP_OK                    = 0,
    FP_ERR_GENERAL           = -1,
    FP_ERR_INVALID_PARAM     = -2,
    FP_ERR_BAD_MAGIC         = -3,
    FP_ERR_BAD_VERSION       = -4,
    FP_ERR_BAD_CHECKSUM      = -5,
    FP_ERR_BAD_LENGTH        = -6,
    FP_ERR_BUF_TOO_SMALL     = -7,
    FP_ERR_OUT_OF_MEMORY     = -8,
    FP_ERR_NOT_FOUND         = -9,
    FP_ERR_TIMEOUT           = -10,
    FP_ERR_INVALID_STATE     = -11,
    FP_ERR_DECODE_FAILED     = -12,
    FP_ERR_COMPRESSION_FAIL  = -13,
    FP_ERR_FRAGMENT_MISSING  = -14,
    FP_ERR_SECURITY_ERROR    = -15,
    FP_ERR_SESSION_LIMIT     = -16,
    FP_ERR_ALREADY_EXISTS    = -17,
    FP_ERR_CALLBACK_ERROR    = -18,
    FP_ERR_UNSUPPORTED_TYPE  = -19,
    FP_ERR_INTERNAL          = -99
} fp_error_t;

typedef enum {
    FP_FRAME_CONTROL    = 0x0001,
    FP_FRAME_DATA       = 0x0002,
    FP_FRAME_STREAM     = 0x0003,
    FP_FRAME_FRAGMENT   = 0x0004,
    FP_FRAME_SECURITY   = 0x0005,
    FP_FRAME_KEEPALIVE  = 0x0006,
    FP_FRAME_CONFIG     = 0x0007,
    FP_FRAME_ERROR      = 0x0008
} fp_frame_type_t;

typedef enum {
    FP_TLV_NONE          = 0x0000,
    FP_TLV_PAYLOAD       = 0x0001,
    FP_TLV_SEGMENT       = 0x0002,
    FP_TLV_SESSION_INFO  = 0x0003,
    FP_TLV_AUTH          = 0x0004,
    FP_TLV_CERTIFICATE   = 0x0005,
    FP_TLV_SIGNATURE     = 0x0006,
    FP_TLV_COMPRESSED    = 0x0007,
    FP_TLV_ENCRYPTED     = 0x0008,
    FP_TLV_TIMESTAMP     = 0x0009,
    FP_TLV_SEQUENCE      = 0x000A,
    FP_TLV_EXTENSION     = 0x000B,
    FP_TLV_PADDING       = 0x000C,
    FP_TLV_CONFIG_PARAM  = 0x000D,
    FP_TLV_HEARTBEAT     = 0x000E,
    FP_TLV_REDIRECT      = 0x000F
} fp_tlv_type_t;

typedef enum {
    FP_SESSION_NEW      = 0,
    FP_SESSION_ACTIVE   = 1,
    FP_SESSION_SUSPEND  = 2,
    FP_SESSION_CLOSING  = 3,
    FP_SESSION_CLOSED   = 4
} fp_session_state_t;

typedef enum {
    FP_COMPRESS_NONE    = 0,
    FP_COMPRESS_LZ4     = 1,
    FP_COMPRESS_ZLIB    = 2,
    FP_COMPRESS_CUSTOM  = 3
} fp_compression_algo_t;

typedef enum {
    FP_CIPHER_NONE      = 0,
    FP_CIPHER_AES128    = 1,
    FP_CIPHER_AES256    = 2,
    FP_CIPHER_CHACHA20  = 3
} fp_cipher_algo_t;

typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint16_t version_major;
    uint16_t version_minor;
    uint32_t flags;
    uint32_t total_length;
    uint16_t frame_type;
    uint16_t header_ext_len;
    uint32_t checksum;
    uint32_t sequence;
    uint32_t session_id;
} fp_frame_header_t;

typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint16_t version_major;
    uint16_t version_minor;
    uint32_t flags;
    uint32_t total_length;
    uint16_t frame_type;
    uint16_t header_ext_len;
    uint32_t checksum;
    uint32_t sequence;
    uint32_t session_id;
    uint32_t ext_fields[2];
} fp_frame_header_v3_t;

typedef struct __attribute__((packed)) {
    uint16_t tag;
    uint16_t length;
    uint8_t  value[];
} fp_tlv_item_t;

typedef struct {
    uint8_t* data;
    uint32_t length;
    uint32_t capacity;
    uint32_t offset;
} fp_buffer_t;

typedef struct fp_session_t {
    uint32_t session_id;
    fp_session_state_t state;
    uint32_t flags;
    uint32_t creation_time;
    uint32_t last_activity;
    uint32_t keepalive_seq;
    uint32_t timeout;
    uint8_t* recv_buffer;
    uint32_t recv_len;
    uint32_t recv_cap;
    uint8_t* send_buffer;
    uint32_t send_len;
    uint32_t send_cap;
    void* crypto_ctx;
    void* user_data;
    uint32_t ref_count;
    struct fp_session_t* next;
    struct fp_session_t* prev;
} fp_session_t;

typedef struct fp_stream_chunk_t {
    uint32_t chunk_id;
    uint32_t sequence_start;
    uint32_t sequence_end;
    uint8_t* data;
    uint32_t length;
    uint32_t total_len;
    uint32_t flags;
    uint32_t timeout;
    bool absorbed;
    bool processed;
    struct fp_stream_chunk_t* next;
} fp_stream_chunk_t;

typedef struct fp_fragment_group_t {
    uint32_t message_id;
    uint32_t fragment_count;
    uint32_t received_count;
    uint32_t total_size;
    uint32_t timeout;
    uint32_t flags;
    uint8_t* reassembly_buf;
    uint32_t reassembly_len;
    uint32_t* fragment_sizes;
    bool* received_map;
    struct fp_fragment_group_t* next;
} fp_fragment_group_t;

typedef struct {
    uint16_t tag;
    uint16_t length;
    uint32_t offset;
    const uint8_t* value;
} fp_tlv_parsed_t;

typedef struct {
    fp_frame_header_t header;
    uint8_t* header_ext;
    uint32_t header_ext_len;
    fp_tlv_parsed_t* tlvs;
    uint32_t tlv_count;
    uint8_t* raw_payload;
    uint32_t payload_len;
    uint32_t frame_size;
} fp_parsed_frame_t;

typedef struct {
    uint8_t sbox[FP_DECODER_TABLE_SIZE];
    uint8_t inv_sbox[FP_DECODER_TABLE_SIZE];
    uint32_t key_length;
    uint8_t* key;
    bool initialized;
} fp_crypto_context_t;

typedef struct {
    uint32_t table[FP_DECODER_TABLE_SIZE];
    uint8_t mapping[FP_DECODER_TABLE_SIZE];
    uint32_t table_size;
    uint32_t flags;
    bool dynamic;
} fp_decoder_table_t;

typedef struct {
    uint8_t* data;
    uint32_t length;
    uint32_t next_offset;
} fp_decoder_state_t;

typedef struct {
    uint32_t config_id;
    uint32_t version;
    uint32_t max_sessions;
    uint32_t timeout_ms;
    uint32_t keepalive_ms;
    uint32_t fragment_timeout_ms;
    uint32_t max_payload_size;
    uint32_t compression_level;
    uint32_t cipher_algo;
    uint32_t log_level;
    uint32_t flags;
    uint64_t features;
    uint8_t reserved[64];
} fp_config_t;

typedef struct {
    uint32_t id;
    uint32_t type;
    uint32_t state;
    uint32_t payload_count;
    struct fp_payload_entry_t* payloads;
    uint32_t payload_capacity;
    void* context;
    bool owned;
} fp_payload_group_t;

typedef struct fp_payload_entry_t {
    uint32_t id;
    uint32_t type;
    uint32_t length;
    uint8_t* data;
    uint32_t flags;
    bool owned;
    bool freed;
    struct fp_payload_entry_t* next;
} fp_payload_entry_t;

typedef void (*fp_async_callback_t)(void* context, int result);

typedef struct {
    fp_async_callback_t callback;
    void* context;
    uint32_t id;
    uint32_t scheduled_time;
    bool active;
} fp_async_entry_t;

typedef struct {
    fp_async_entry_t queue[FP_ASYNC_QUEUE_DEPTH];
    uint32_t head;
    uint32_t tail;
    uint32_t count;
} fp_async_dispatcher_t;

typedef struct {
    uint8_t* data;
    uint32_t length;
    uint32_t offset;
} fp_input_stream_t;

#ifdef __cplusplus
}
#endif

#endif
