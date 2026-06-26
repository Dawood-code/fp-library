#ifndef CORK_PARSER_H
#define CORK_PARSER_H

#include "cork/types.h"
#include "cork/reader.h"
#include "cork/buffer.h"
#include "cork/session.h"
#include "cork/message.h"
#include "cork/schema.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct cork_frame {
    uint8_t version;
    uint8_t flags;
    uint32_t payload_len;
    uint8_t payload_type;
    const uint8_t *payload;
    uint32_t checksum;
} cork_frame;

typedef struct cork_parser {
    cork_session *sessions[64];
    uint32_t session_count;
    cork_schema *active_schema;
    cork_buffer *scratch;
    cork_buffer *message_pool;
    uint32_t parse_count;
    bool strict_checksums;
} cork_parser;

cork_status cork_parser_init(cork_parser *parser);
void cork_parser_destroy(cork_parser *parser);
cork_status cork_parser_feed(cork_parser *parser, const void *data, uint32_t size);
cork_status cork_parser_process_frame(cork_parser *parser, const cork_frame *frame);
cork_status cork_parser_handle_message(cork_parser *parser, const cork_frame *frame);
cork_status cork_parser_handle_session(cork_parser *parser, const cork_frame *frame);
cork_status cork_parser_handle_transaction(cork_parser *parser, const cork_frame *frame);
cork_status cork_parser_handle_group(cork_parser *parser, const cork_frame *frame);

cork_session *cork_parser_find_session(cork_parser *parser, cork_session_id sid);
cork_status cork_parser_register_session(cork_parser *parser, cork_session *session);
void cork_parser_unregister_session(cork_parser *parser, cork_session_id sid);

#ifdef __cplusplus
}
#endif

#endif
