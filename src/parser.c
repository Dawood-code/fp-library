#include "cork/parser.h"
#include "cork/decoder.h"
#include "cork/encoder.h"
#include <stdlib.h>
#include <string.h>

cork_status cork_parser_init(cork_parser *parser) {
    memset(parser, 0, sizeof(*parser));
    parser->active_schema = NULL;
    parser->strict_checksums = false;
    parser->group_depth = 0;

    parser->scratch = (cork_buffer *)malloc(sizeof(cork_buffer));
    parser->message_pool = (cork_buffer *)malloc(sizeof(cork_buffer));
    if (!parser->scratch || !parser->message_pool) {
        free(parser->scratch);
        free(parser->message_pool);
        return CORK_ERR_NOMEM;
    }

    cork_buffer_init(parser->scratch);
    cork_buffer_init(parser->message_pool);
    return CORK_OK;
}

void cork_parser_destroy(cork_parser *parser) {
    for (uint32_t i = 0; i < parser->session_count; i++) {
        if (parser->sessions[i]) {
            cork_session_destroy(parser->sessions[i]);
            parser->sessions[i] = NULL;
        }
    }

    cork_buffer_destroy(parser->scratch);
    free(parser->scratch);
    cork_buffer_destroy(parser->message_pool);
    free(parser->message_pool);

    parser->session_count = 0;
}

cork_session *cork_parser_find_session(cork_parser *parser, cork_session_id sid) {
    for (uint32_t i = 0; i < parser->session_count; i++) {
        if (parser->sessions[i] && parser->sessions[i]->session_id == sid && !parser->sessions[i]->destroyed) {
            return parser->sessions[i];
        }
    }
    return NULL;
}

cork_status cork_parser_register_session(cork_parser *parser, cork_session *session) {
    if (parser->session_count >= 64) return CORK_ERR_OVERFLOW;
    parser->sessions[parser->session_count++] = session;
    return CORK_OK;
}

void cork_parser_unregister_session(cork_parser *parser, cork_session_id sid) {
    for (uint32_t i = 0; i < parser->session_count; i++) {
        if (parser->sessions[i] && parser->sessions[i]->session_id == sid) {
            cork_session_destroy(parser->sessions[i]);
            parser->sessions[i] = parser->sessions[parser->session_count - 1];
            parser->sessions[parser->session_count - 1] = NULL;
            parser->session_count--;
            return;
        }
    }
}

cork_status cork_parser_process_frame(cork_parser *parser, const cork_frame *frame) {
    switch (frame->payload_type) {
        case CORK_PAYLOAD_MESSAGE:
            return cork_parser_handle_message(parser, frame);
        case CORK_PAYLOAD_SESSION:
            return cork_parser_handle_session(parser, frame);
        case CORK_PAYLOAD_TRANSACT:
            return cork_parser_handle_transaction(parser, frame);
        case CORK_PAYLOAD_GROUP:
            return cork_parser_handle_group(parser, frame);
        default:
            return CORK_OK;
    }
}

cork_status cork_parser_handle_message(cork_parser *parser, const cork_frame *frame) {
    cork_buffer_clear(parser->message_pool);

    cork_message msg;
    cork_status status = cork_message_init(&msg, parser->message_pool);
    if (status != CORK_OK) return status;

    cork_reader rd;
    cork_reader_init(&rd, frame->payload, frame->payload_len);

    status = cork_message_decode(&msg, &rd, parser->active_schema, 0);

    if (status == CORK_OK && parser->session_count > 0) {
        cork_session *sess = parser->sessions[parser->session_count - 1];
        if (sess && !sess->destroyed) {
            cork_message_resolve_resources(&msg, (void *)sess);
        }
    }

    cork_message_destroy(&msg);
    return status;
}

cork_status cork_parser_handle_session(cork_parser *parser, const cork_frame *frame) {
    if (frame->payload_len < 5) return CORK_ERR_TRUNCATED;

    cork_reader rd;
    cork_reader_init(&rd, frame->payload, frame->payload_len);

    uint8_t command;
    cork_status status = cork_reader_read_byte(&rd, &command);
    if (status != CORK_OK) return status;

    uint32_t session_id;
    status = cork_reader_read_fixed32(&rd, &session_id);
    if (status != CORK_OK) return status;

    switch (command) {
        case CORK_SESSION_CREATE: {
            cork_session *session;
            status = cork_session_create(&session, session_id);
            if (status != CORK_OK) return status;
            return cork_parser_register_session(parser, session);
        }

        case CORK_SESSION_DESTROY: {
            cork_parser_unregister_session(parser, session_id);
            return CORK_OK;
        }

        case CORK_SESSION_RESOURCE: {
            if (frame->payload_len < 13) return CORK_ERR_TRUNCATED;

            uint32_t resource_id;
            status = cork_reader_read_fixed32(&rd, &resource_id);
            if (status != CORK_OK) return status;

            cork_session *session = cork_parser_find_session(parser, session_id);
            if (!session) return CORK_ERR_SESSION;

            uint32_t res_type;
            status = cork_reader_read_fixed32(&rd, &res_type);
            if (status != CORK_OK) return status;

            uint32_t data_size = frame->payload_len - 13;
            cork_resource *res;
            status = cork_resource_create(&res, res_type, rd.data + rd.offset, data_size);
            if (status != CORK_OK) return status;

            if (session->transaction && session->transaction->active) {
                uint32_t tc = session->transaction->resource_count;
                uint32_t new_count = tc + 1;
                cork_resource_id *new_ids = (cork_resource_id *)realloc(
                    session->transaction->resource_ids, new_count * sizeof(cork_resource_id));
                cork_resource **new_res = (cork_resource **)realloc(
                    session->transaction->resources, new_count * sizeof(cork_resource *));
                if (!new_ids || !new_res) {
                    free(new_ids);
                    free(new_res);
                    cork_resource_release(res);
                    return CORK_ERR_NOMEM;
                }
                session->transaction->resource_ids = new_ids;
                session->transaction->resources = new_res;
                session->transaction->resource_ids[tc] = resource_id;
                session->transaction->resources[tc] = res;
                session->transaction->resource_count = new_count;

                cork_resource_retain(res);
                return cork_session_add_resource(session, res, resource_id);
            }

            return cork_session_add_resource(session, res, resource_id);
        }

        case CORK_SESSION_LINK: {
            if (frame->payload_len < 9) return CORK_ERR_TRUNCATED;
            uint32_t target_id;
            status = cork_reader_read_fixed32(&rd, &target_id);
            if (status != CORK_OK) return status;

            cork_session *src = cork_parser_find_session(parser, session_id);
            cork_session *dst = cork_parser_find_session(parser, target_id);
            if (!src || !dst) return CORK_ERR_SESSION;

            return cork_session_transfer_resource(src, dst, session_id);
        }

        case CORK_SESSION_UNLINK: {
            cork_session *session = cork_parser_find_session(parser, session_id);
            if (!session) return CORK_ERR_SESSION;
            break;
        }

        default:
            return CORK_ERR_INVALID;
    }

    return CORK_OK;
}

cork_status cork_parser_handle_transaction(cork_parser *parser, const cork_frame *frame) {
    if (frame->payload_len < 5) return CORK_ERR_TRUNCATED;

    cork_reader rd;
    cork_reader_init(&rd, frame->payload, frame->payload_len);

    uint8_t command;
    cork_status status = cork_reader_read_byte(&rd, &command);
    if (status != CORK_OK) return status;

    uint32_t session_id;
    status = cork_reader_read_fixed32(&rd, &session_id);
    if (status != CORK_OK) return status;

    cork_session *session = cork_parser_find_session(parser, session_id);
    if (!session) return CORK_ERR_SESSION;

    switch (command) {
        case CORK_TRANSACT_BEGIN: {
            uint32_t trans_id = 0;
            if (frame->payload_len >= 9) {
                cork_reader_read_fixed32(&rd, &trans_id);
            }
            return cork_session_begin_transaction(session, trans_id);
        }
        case CORK_TRANSACT_COMMIT:
            return cork_session_commit_transaction(session);
        case CORK_TRANSACT_ROLLBACK:
            return cork_session_rollback_transaction(session);
        default:
            return CORK_ERR_INVALID;
    }
}

cork_status cork_parser_handle_group(cork_parser *parser, const cork_frame *frame) {
    if (parser->group_depth >= CORK_MAX_NESTING) return CORK_ERR_DEPTH;
    parser->group_depth++;

    cork_reader rd;
    cork_reader_init(&rd, frame->payload, frame->payload_len);

    while (cork_reader_remaining(&rd) > 0) {
        uint32_t magic;
        if (cork_reader_read_fixed32(&rd, &magic) != CORK_OK) break;
        if (magic != CORK_MAGIC) { parser->group_depth--; return CORK_ERR_CORRUPT; }

        uint8_t version, flags;
        cork_reader_read_byte(&rd, &version);
        cork_reader_read_byte(&rd, &flags);

        uint32_t sub_payload_len;
        cork_reader_read_fixed32(&rd, &sub_payload_len);

        uint8_t sub_payload_type;
        cork_reader_read_byte(&rd, &sub_payload_type);

        if (sub_payload_len > cork_reader_remaining(&rd)) { parser->group_depth--; return CORK_ERR_TRUNCATED; }

        cork_frame sub_frame;
        sub_frame.version = version;
        sub_frame.flags = flags;
        sub_frame.payload_len = sub_payload_len;
        sub_frame.payload_type = sub_payload_type;
        sub_frame.payload = rd.data + rd.offset;
        sub_frame.checksum = 0;

        cork_status status = cork_parser_process_frame(parser, &sub_frame);
        if (status != CORK_OK && status != CORK_ERR_NOT_FOUND) { parser->group_depth--; return status; }

        cork_reader_skip(&rd, sub_payload_len + 4);
    }

    parser->group_depth--;
    return CORK_OK;
}

cork_status cork_parser_feed(cork_parser *parser, const void *data, uint32_t size) {
    cork_reader rd;
    cork_reader_init(&rd, data, size);

    while (cork_reader_remaining(&rd) > 0) {
        uint32_t magic;
        cork_status status = cork_reader_read_fixed32(&rd, &magic);
        if (status != CORK_OK) return status;

        if (magic != CORK_MAGIC) {
            uint8_t byte;
            cork_reader_read_byte(&rd, &byte);
            rd.offset -= 4;
            rd.offset++;
            continue;
        }

        uint8_t version;
        status = cork_reader_read_byte(&rd, &version);
        if (status != CORK_OK) return status;

        uint8_t flags;
        status = cork_reader_read_byte(&rd, &flags);
        if (status != CORK_OK) return status;

        uint32_t payload_len;
        status = cork_reader_read_fixed32(&rd, &payload_len);
        if (status != CORK_OK) return status;

        uint8_t payload_type;
        status = cork_reader_read_byte(&rd, &payload_type);
        if (status != CORK_OK) return status;

        if (payload_len > cork_reader_remaining(&rd)) return CORK_ERR_TRUNCATED;

        cork_frame frame;
        frame.version = version;
        frame.flags = flags;
        frame.payload_len = payload_len;
        frame.payload_type = payload_type;
        frame.payload = rd.data + rd.offset;

        cork_reader_skip(&rd, payload_len);

        if (rd.offset + 4 <= rd.size) {
            cork_reader_read_fixed32(&rd, &frame.checksum);
        } else {
            frame.checksum = 0;
        }

        parser->parse_count++;
        status = cork_parser_process_frame(parser, &frame);
        if (status != CORK_OK && status != CORK_ERR_NOT_FOUND && status != CORK_ERR_SESSION) {
            return status;
        }
    }

    return CORK_OK;
}

cork_status cork_parser_set_schema(cork_parser *parser, cork_schema *schema) {
    parser->active_schema = schema;
    return CORK_OK;
}

cork_schema *cork_parser_get_schema(const cork_parser *parser) {
    return parser->active_schema;
}

cork_status cork_parser_set_strict(cork_parser *parser, bool strict) {
    parser->strict_checksums = strict;
    return CORK_OK;
}

bool cork_parser_get_strict(const cork_parser *parser) {
    return parser->strict_checksums;
}

uint32_t cork_parser_count(const cork_parser *parser) {
    return parser->parse_count;
}

cork_status cork_parser_reset(cork_parser *parser) {
    for (uint32_t i = 0; i < parser->session_count; i++) {
        if (parser->sessions[i]) {
            cork_session_destroy(parser->sessions[i]);
            parser->sessions[i] = NULL;
        }
    }
    parser->session_count = 0;
    parser->parse_count = 0;
    parser->group_depth = 0;
    cork_buffer_clear(parser->scratch);
    cork_buffer_clear(parser->message_pool);
    return CORK_OK;
}

cork_status cork_parser_get_stats(const cork_parser *parser, uint32_t *frames, uint32_t *errors) {
    if (frames) *frames = parser->parse_count;
    if (errors) *errors = 0;
    return CORK_OK;
}

cork_status cork_parser_handle_query(cork_parser *parser, const cork_frame *frame) {
    (void)parser;
    (void)frame;
    return CORK_OK;
}

cork_status cork_parser_register_default_schema(cork_parser *parser) {
    if (!parser->active_schema) {
        parser->active_schema = (cork_schema *)calloc(1, sizeof(cork_schema));
        if (!parser->active_schema) return CORK_ERR_NOMEM;
        cork_schema_init(parser->active_schema);
        cork_schema_add_field(parser->active_schema, 1, CORK_FIELD_STRING, 65535);
        cork_schema_add_field(parser->active_schema, 2, CORK_FIELD_MESSAGE, 0);
        cork_schema_add_field(parser->active_schema, 3, CORK_FIELD_INT32, 0);
        cork_schema_add_field(parser->active_schema, 4, CORK_FIELD_BYTES, 65535);
        cork_schema_add_field(parser->active_schema, 6, CORK_FIELD_RESOURCE, 0);
    }
    return CORK_OK;
}

cork_session *cork_parser_create_session(cork_parser *parser, cork_session_id sid) {
    cork_session *session;
    cork_status status = cork_session_create(&session, sid);
    if (status != CORK_OK) return NULL;
    status = cork_parser_register_session(parser, session);
    if (status != CORK_OK) {
        cork_session_destroy(session);
        return NULL;
    }
    return session;
}



/* end of parser.c */
