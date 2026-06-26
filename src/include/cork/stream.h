#ifndef CORK_STREAM_H
#define CORK_STREAM_H

#include "cork/types.h"
#include "cork/buffer.h"
#include "cork/writer.h"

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

cork_status cork_stream_read_line(cork_stream *st, char *buf, uint32_t buf_size);
cork_status cork_stream_read_varint(cork_stream *st, uint64_t *value);
cork_status cork_stream_read_byte(cork_stream *st, uint8_t *value);
cork_status cork_stream_find(cork_stream *st, uint8_t byte, uint32_t *pos);
cork_status cork_stream_mark(cork_stream *st);
cork_status cork_stream_reset_to_mark(cork_stream *st);
bool cork_stream_is_eof(const cork_stream *st);
cork_status cork_stream_read_to_buffer(cork_stream *st, cork_buffer *buf, uint32_t len);
cork_status cork_stream_read_fixed_bytes(cork_stream *st, void *buf, uint32_t len);
cork_status cork_stream_skip_until(cork_stream *st, uint8_t delimiter, uint32_t *skipped);
cork_status cork_stream_peek_ahead(cork_stream *st, uint8_t *buf, uint32_t len, uint32_t ahead);
uint32_t cork_stream_tell(const cork_stream *st);
int cork_stream_memcmp(const cork_stream *a, const cork_stream *b);
cork_status cork_stream_hexdump(const cork_stream *st, void (*print_fn)(const char *));
cork_status cork_stream_skip_whitespace(cork_stream *st);
cork_status cork_stream_read_until(cork_stream *st, uint8_t delimiter, cork_buffer *buf);
cork_status cork_stream_copy_to(cork_stream *st, cork_buffer *buf, uint32_t len);
cork_status cork_stream_find_reverse(cork_stream *st, uint8_t byte, uint32_t *pos);
uint16_t cork_stream_read_uint16_be(cork_stream *st);
uint32_t cork_stream_read_uint32_be(cork_stream *st);
uint64_t cork_stream_read_uint64_be(cork_stream *st);
uint16_t cork_stream_read_uint16_le(cork_stream *st);
uint32_t cork_stream_read_uint32_le(cork_stream *st);
uint64_t cork_stream_read_uint64_le(cork_stream *st);
cork_status cork_stream_write_to(cork_stream *st, cork_writer *wr);

#ifdef __cplusplus
}
#endif

#endif



/* end of stream.h */
