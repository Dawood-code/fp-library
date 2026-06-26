#ifndef CORK_STREAM_H
#define CORK_STREAM_H

#include "cork/types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    CORK_STREAM_BUFFER,
    CORK_STREAM_FILE,
    CORK_STREAM_SOCKET
} cork_stream_type;

typedef struct cork_stream {
    cork_stream_type type;
    const uint8_t *data;
    uint32_t size;
    uint32_t offset;
    uint32_t session_id;
    uint32_t flags;
} cork_stream;

cork_status cork_stream_init(cork_stream *st, const void *data, uint32_t size);
cork_status cork_stream_read(cork_stream *st, void *buf, uint32_t len);
cork_status cork_stream_read_uint32(cork_stream *st, uint32_t *value);
cork_status cork_stream_peek(cork_stream *st, uint8_t *value);
cork_status cork_stream_skip(cork_stream *st, uint32_t count);
bool cork_stream_has_data(const cork_stream *st);
uint32_t cork_stream_remaining(const cork_stream *st);

#ifdef __cplusplus
}
#endif

#endif
