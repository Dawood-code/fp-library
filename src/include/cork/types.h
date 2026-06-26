#ifndef CORK_TYPES_H
#define CORK_TYPES_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CORK_MAGIC              0x4B524F43
#define CORK_VERSION            0x01
#define CORK_MAX_NESTING        64
#define CORK_MAX_FIELDS         1024
#define CORK_MAX_RESOURCES      256
#define CORK_DEFAULT_BUF_SIZE   4096
#define CORK_SHADOW_SLOTS       32
#define CORK_MAX_MESSAGE_SIZE   16777216
#define CORK_MAX_FRAME_SIZE     33554432
#define CORK_MIN_POOL_BLOCK     1024
#define CORK_DEFAULT_CORPUS_SIZE 256
#define CORK_PROTOCOL_VERSION   1
#define CORK_MAX_PATH_DEPTH     64
#define CORK_ID_MASK            0x00FFFFFF
#define CORK_VERSION_MASK       0xFF000000
#define CORK_FLAG_COMPRESSED    0x01
#define CORK_FLAG_ENCRYPTED     0x02
#define CORK_FLAG_SIGNED        0x04
#define CORK_FLAG_DELTA         0x08
#define CORK_FLAG_STREAMING     0x10
#define CORK_FLAG_BATCH         0x20

typedef enum {
    CORK_OK              = 0,
    CORK_ERR_TRUNCATED   = -1,
    CORK_ERR_CORRUPT     = -2,
    CORK_ERR_OVERFLOW    = -3,
    CORK_ERR_NOMEM       = -4,
    CORK_ERR_TYPE        = -5,
    CORK_ERR_STATE       = -6,
    CORK_ERR_NOT_FOUND   = -7,
    CORK_ERR_CHECKSUM    = -8,
    CORK_ERR_DEPTH       = -9,
    CORK_ERR_BOUNDS      = -10,
    CORK_ERR_SESSION     = -11,
    CORK_ERR_INVALID     = -12
} cork_status;

typedef enum {
    CORK_WIRE_VARINT     = 0,
    CORK_WIRE_FIXED64    = 1,
    CORK_WIRE_LENGTH     = 2,
    CORK_WIRE_FIXED32    = 5
} cork_wire_type;

typedef enum {
    CORK_FIELD_INT32     = 0,
    CORK_FIELD_INT64     = 1,
    CORK_FIELD_UINT32    = 2,
    CORK_FIELD_UINT64    = 3,
    CORK_FIELD_STRING    = 4,
    CORK_FIELD_BYTES     = 5,
    CORK_FIELD_MESSAGE   = 6,
    CORK_FIELD_BOOL      = 7,
    CORK_FIELD_FLOAT     = 8,
    CORK_FIELD_DOUBLE    = 9,
    CORK_FIELD_ENUM      = 10,
    CORK_FIELD_RESOURCE  = 11
} cork_field_type;

typedef enum {
    CORK_PAYLOAD_MESSAGE   = 0x01,
    CORK_PAYLOAD_SESSION   = 0x02,
    CORK_PAYLOAD_TRANSACT  = 0x03,
    CORK_PAYLOAD_QUERY     = 0x04,
    CORK_PAYLOAD_GROUP     = 0x05
} cork_payload_type;

typedef enum {
    CORK_SESSION_CREATE    = 0x01,
    CORK_SESSION_DESTROY   = 0x02,
    CORK_SESSION_LINK      = 0x03,
    CORK_SESSION_UNLINK    = 0x04,
    CORK_SESSION_RESOURCE  = 0x05
} cork_session_command;

typedef enum {
    CORK_TRANSACT_BEGIN    = 0x01,
    CORK_TRANSACT_COMMIT   = 0x02,
    CORK_TRANSACT_ROLLBACK = 0x03
} cork_transact_command;

typedef enum {
    CORK_RESOURCE_BUFFER   = 0x01,
    CORK_RESOURCE_STREAM   = 0x02,
    CORK_RESOURCE_MESSAGE  = 0x03,
    CORK_RESOURCE_SHARED   = 0x04
} cork_resource_type;

typedef uint32_t cork_session_id;
typedef uint32_t cork_resource_id;
typedef uint32_t cork_transaction_id;
typedef uint32_t cork_timestamp;
typedef uint64_t cork_flags64;

typedef enum {
    CORK_ENCODING_BINARY      = 0,
    CORK_ENCODING_JSON        = 1,
    CORK_ENCODING_MSGPACK     = 2,
    CORK_ENCODING_CBOR        = 3,
    CORK_ENCODING_UBJSON      = 4,
    CORK_ENCODING_BSON        = 5,
    CORK_ENCODING_XML         = 6
} cork_encoding_format;

typedef enum {
    CORK_COMPRESS_NONE        = 0,
    CORK_COMPRESS_ZLIB        = 1,
    CORK_COMPRESS_LZ4         = 2,
    CORK_COMPRESS_SNAPPY      = 3,
    CORK_COMPRESS_ZSTD        = 4
} cork_compress_type;

typedef enum {
    CORK_HASH_NONE            = 0,
    CORK_HASH_CRC32           = 1,
    CORK_HASH_MURMUR3         = 2,
    CORK_HASH_SIPHASH         = 3,
    CORK_HASH_SHA256          = 4
} cork_hash_type;

typedef enum {
    CORK_CURSOR_BEFORE_FIRST  = 0,
    CORK_CURSOR_ON_FIELD      = 1,
    CORK_CURSOR_AFTER_LAST    = 2,
    CORK_CURSOR_ERROR         = 3
} cork_cursor_state;

typedef enum {
    CORK_ACCESS_READ          = 0x01,
    CORK_ACCESS_WRITE         = 0x02,
    CORK_ACCESS_CREATE        = 0x04,
    CORK_ACCESS_DELETE        = 0x08,
    CORK_ACCESS_EXECUTE       = 0x10,
    CORK_ACCESS_REFERENCE     = 0x20,
    CORK_ACCESS_OWNER         = 0x40,
    CORK_ACCESS_ADMIN         = 0x80
} cork_access_rights;

typedef enum {
    CORK_MERGE_REPLACE        = 0,
    CORK_MERGE_KEEP           = 1,
    CORK_MERGE_DEEP           = 2,
    CORK_MERGE_ARRAY_CONCAT   = 3,
    CORK_MERGE_ARRAY_MERGE    = 4,
    CORK_MERGE_ERROR_ON_CONFLICT = 5,
    CORK_MERGE_OVERRIDE       = 6
} cork_merge_strategy;

typedef enum {
    CORK_SCOPE_LOCAL          = 0,
    CORK_SCOPE_SESSION        = 1,
    CORK_SCOPE_GLOBAL         = 2,
    CORK_SCOPE_TRANSACTION    = 3,
    CORK_SCOPE_MESSAGE        = 4
} cork_scope_type;

typedef struct cork_version {
    uint8_t major;
    uint8_t minor;
    uint16_t patch;
    uint32_t build;
    char tag[32];
} cork_version;

typedef struct cork_range {
    uint32_t start;
    uint32_t end;
    uint32_t step;
} cork_range;

typedef struct cork_interval {
    uint64_t start_time;
    uint64_t end_time;
    uint32_t flags;
} cork_interval;

typedef struct cork_key {
    uint32_t id;
    uint32_t type;
    uint32_t length;
    const uint8_t *data;
} cork_key;

typedef struct cork_binding {
    uint32_t field_number;
    uint32_t target_index;
    uint32_t conversion_type;
    uint32_t flags;
} cork_binding;

#ifdef __cplusplus
}
#endif

#endif



/* end of types.h */
