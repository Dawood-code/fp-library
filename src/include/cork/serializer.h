#ifndef CORK_SERIALIZER_H
#define CORK_SERIALIZER_H

#include "cork/types.h"
#include "cork/message.h"
#include "cork/ast.h"
#include "cork/buffer.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    CORK_SERIALIZE_BINARY   = 0,
    CORK_SERIALIZE_JSON     = 1,
    CORK_SERIALIZE_DEBUG    = 2,
    CORK_SERIALIZE_COMPACT  = 3,
    CORK_SERIALIZE_HEX      = 4
} cork_serialize_format;

typedef struct cork_serializer_options {
    cork_serialize_format format;
    bool pretty_print;
    uint32_t indent_size;
    bool include_field_numbers;
    bool include_types;
    bool escape_unicode;
    uint32_t max_string_length;
    bool sort_fields;
    bool null_terminated;
} cork_serializer_options;

typedef struct cork_serializer {
    cork_buffer *output;
    cork_serializer_options opts;
    uint32_t indent_level;
    bool needs_separator;
    uint32_t field_count;
} cork_serializer;

cork_status cork_serializer_init(cork_serializer *ser, cork_buffer *output);
void cork_serializer_set_options(cork_serializer *ser, const cork_serializer_options *opts);
cork_status cork_serialize_message(cork_serializer *ser, const cork_message *msg);
cork_status cork_serialize_ast(cork_serializer *ser, const cork_ast *ast);
cork_status cork_serialize_field(cork_serializer *ser, const cork_field_value *fv);
cork_status cork_serialize_field_json(cork_serializer *ser, const cork_field_value *fv);
cork_status cork_serialize_debug(cork_serializer *ser, const cork_message *msg);
cork_status cork_serialize_binary(cork_serializer *ser, const cork_message *msg);
cork_status cork_serialize_hex(cork_serializer *ser, const void *data, uint32_t len);
void cork_serializer_indent(cork_serializer *ser);
void cork_serializer_newline(cork_serializer *ser);
cork_status cork_serialize_json_value(cork_serializer *ser, const cork_field_value *fv);
cork_status cork_serialize_json_message(cork_serializer *ser, const cork_message *msg);
cork_status cork_serialize_proto(cork_serializer *ser, const cork_message *msg);
cork_status cork_serialize_xml(cork_serializer *ser, const cork_message *msg, const char *root_name);
void cork_serializer_set_indent(cork_serializer *ser, uint32_t indent);
uint32_t cork_serializer_get_indent(const cork_serializer *ser);
cork_status cork_serializer_flush(cork_serializer *ser);

#ifdef __cplusplus
}
#endif

#endif



/* end of serializer.h */
