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

#ifdef __cplusplus
}
#endif

#endif
