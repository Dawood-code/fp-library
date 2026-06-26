#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "cork/decoder.h"
#include "cork/message.h"
#include "cork/schema.h"
#include "cork/buffer.h"

static cork_schema *schema = NULL;

extern "C" int LLVMFuzzerInitialize(int *argc, char ***argv) {
    (void)argc;
    (void)argv;

    schema = (cork_schema *)malloc(sizeof(cork_schema));
    if (schema) {
        cork_schema_init(schema);
        cork_schema_add_field(schema, 1, CORK_FIELD_STRING, 65535);
        cork_schema_add_field(schema, 2, CORK_FIELD_MESSAGE, 0);
        cork_schema_add_field(schema, 3, CORK_FIELD_INT32, 0);
        cork_schema_add_field(schema, 4, CORK_FIELD_BYTES, 65535);
        cork_schema_add_field(schema, 5, CORK_FIELD_MESSAGE, 0);
        cork_schema_add_field(schema, 6, CORK_FIELD_RESOURCE, 0);
        cork_schema_add_field(schema, 7, CORK_FIELD_INT64, 0);
        cork_schema_add_field(schema, 8, CORK_FIELD_BOOL, 0);
        cork_schema_add_field(schema, 9, CORK_FIELD_FLOAT, 0);
        cork_schema_add_field(schema, 10, CORK_FIELD_MESSAGE, 0);
        cork_schema_add_field(schema, 11, CORK_FIELD_STRING, 128);
        cork_schema_add_field(schema, 12, CORK_FIELD_BYTES, 4096);
        cork_schema_add_field(schema, 13, CORK_FIELD_DOUBLE, 0);
        cork_schema_add_field(schema, 14, CORK_FIELD_MESSAGE, 0);
        cork_schema_add_field(schema, 15, CORK_FIELD_ENUM, 0);
    }
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (!schema || size < 4) return 0;

    cork_buffer pool;
    cork_buffer_init(&pool);

    cork_message msg;
    cork_status status = cork_message_init(&msg, &pool);
    if (status != CORK_OK) {
        cork_buffer_destroy(&pool);
        return 0;
    }

    cork_reader rd;
    cork_reader_init(&rd, data, (uint32_t)size);

    status = cork_message_decode(&msg, &rd, schema, 0);

    if (status == CORK_OK) {
        for (uint32_t i = 0; i < msg.field_count; i++) {
            cork_field_value *fv = &msg.fields[i];
            if (fv->wire_type == CORK_WIRE_LENGTH && fv->value.bytes.data && fv->value.bytes.data_len > 0) {
                volatile uint8_t tmp = ((volatile uint8_t *)fv->value.bytes.data)[fv->value.bytes.data_len - 1];
                (void)tmp;
            }
        }
    }

    cork_message_destroy(&msg);
    cork_buffer_destroy(&pool);

    return 0;
}
