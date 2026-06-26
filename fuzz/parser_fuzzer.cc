#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "cork/parser.h"
#include "cork/session.h"
#include "cork/message.h"
#include "cork/encoder.h"

static cork_parser *parser = NULL;

extern "C" int LLVMFuzzerInitialize(int *argc, char ***argv) {
    (void)argc;
    (void)argv;

    parser = (cork_parser *)malloc(sizeof(cork_parser));
    if (parser) {
        cork_parser_init(parser);
        parser->strict_checksums = false;
    }
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (!parser || size < 16) return 0;

    cork_buffer_clear(parser->scratch);
    cork_buffer_clear(parser->message_pool);

    cork_status status = cork_parser_feed(parser, data, (uint32_t)size);

    if (status == CORK_OK && parser->session_count > 0) {
        cork_session *sess = parser->sessions[parser->session_count - 1];
        if (sess && !sess->destroyed && sess->pending_message) {
            cork_message *msg = sess->pending_message;
            for (uint32_t i = 0; i < msg->field_count; i++) {
                cork_field_value *fv = &msg->fields[i];
                if (fv->field_type == CORK_FIELD_RESOURCE && fv->value.res.resource) {
                    cork_resource_ref *ref = fv->value.res.resource;
                    if (ref->resolved_ptr && ref->ptr_size > 0) {
                        volatile uint8_t tmp = ((volatile uint8_t *)ref->resolved_ptr)[0];
                        (void)tmp;
                    }
                }
                if (fv->wire_type == CORK_WIRE_LENGTH && fv->value.bytes.data && fv->value.bytes.data_len > 0) {
                    volatile uint8_t tmp = ((volatile uint8_t *)fv->value.bytes.data)[0];
                    (void)tmp;
                }
            }
        }
    }

    for (uint32_t i = 0; i < parser->session_count; i++) {
        if (parser->sessions[i] && !parser->sessions[i]->destroyed) {
            cork_session_detach_message(parser->sessions[i]);
        }
    }

    return 0;
}
