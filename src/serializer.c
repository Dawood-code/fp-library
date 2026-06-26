#include "cork/serializer.h"
#include "cork/encoder.h"
#include "cork/compat.h"
#include <string.h>
#include <stdio.h>

cork_status cork_serializer_init(cork_serializer *ser, cork_buffer *output) {
    memset(ser, 0, sizeof(*ser));
    ser->output = output;
    ser->opts.format = CORK_SERIALIZE_BINARY;
    ser->opts.pretty_print = false;
    ser->opts.indent_size = 2;
    ser->opts.include_field_numbers = true;
    ser->opts.include_types = false;
    ser->opts.escape_unicode = true;
    ser->opts.max_string_length = 65535;
    ser->opts.sort_fields = false;
    ser->opts.null_terminated = false;
    ser->indent_level = 0;
    ser->needs_separator = false;
    ser->field_count = 0;
    return CORK_OK;
}

void cork_serializer_set_options(cork_serializer *ser, const cork_serializer_options *opts) {
    if (opts) ser->opts = *opts;
}

void cork_serializer_indent(cork_serializer *ser) {
    ser->indent_level++;
}

void cork_serializer_newline(cork_serializer *ser) {
    if (ser->opts.pretty_print) {
        cork_buffer_write_byte(ser->output, '\n');
        for (uint32_t i = 0; i < ser->indent_level * ser->opts.indent_size; i++) {
            cork_buffer_write_byte(ser->output, ' ');
        }
    }
}

static cork_status cork_serializer_write_string_escaped(cork_serializer *ser, const char *str, uint32_t len) {
    cork_buffer_write_byte(ser->output, '"');
    for (uint32_t i = 0; i < len && i < ser->opts.max_string_length; i++) {
        uint8_t c = (uint8_t)str[i];
        switch (c) {
            case '"': cork_buffer_write_bytes(ser->output, "\\\"", 2); break;
            case '\\': cork_buffer_write_bytes(ser->output, "\\\\", 2); break;
            case '\n': cork_buffer_write_bytes(ser->output, "\\n", 2); break;
            case '\r': cork_buffer_write_bytes(ser->output, "\\r", 2); break;
            case '\t': cork_buffer_write_bytes(ser->output, "\\t", 2); break;
            default:
                if (c < 0x20) {
                    char esc[8];
                    snprintf(esc, sizeof(esc), "\\u%04x", c);
                    cork_buffer_write_bytes(ser->output, esc, strlen(esc));
                } else {
                    cork_buffer_write_byte(ser->output, c);
                }
                break;
        }
    }
    cork_buffer_write_byte(ser->output, '"');
    return CORK_OK;
}

cork_status cork_serialize_field_json(cork_serializer *ser, const cork_field_value *fv) {
    if (ser->needs_separator) {
        cork_buffer_write_byte(ser->output, ',');
    }
    ser->needs_separator = true;
    cork_serializer_newline(ser);

    char key_buf[32];
    snprintf(key_buf, sizeof(key_buf), "\"%u\":", fv->field_number);
    cork_buffer_write_bytes(ser->output, key_buf, strlen(key_buf));

    switch (fv->field_type) {
        case CORK_FIELD_INT32:
        case CORK_FIELD_INT64:
        case CORK_FIELD_ENUM: {
            char num_buf[32];
            snprintf(num_buf, sizeof(num_buf), "%lld", (long long)fv->value.varint_val);
            cork_buffer_write_bytes(ser->output, num_buf, strlen(num_buf));
            break;
        }
        case CORK_FIELD_UINT32:
        case CORK_FIELD_UINT64: {
            char num_buf[32];
            snprintf(num_buf, sizeof(num_buf), "%llu", (unsigned long long)fv->value.varint_val);
            cork_buffer_write_bytes(ser->output, num_buf, strlen(num_buf));
            break;
        }
        case CORK_FIELD_FLOAT: {
            char num_buf[32];
            float f;
            memcpy(&f, &fv->value.fixed32_val, 4);
            snprintf(num_buf, sizeof(num_buf), "%g", (double)f);
            cork_buffer_write_bytes(ser->output, num_buf, strlen(num_buf));
            break;
        }
        case CORK_FIELD_DOUBLE: {
            char num_buf[32];
            double d;
            memcpy(&d, &fv->value.fixed64_val, 8);
            snprintf(num_buf, sizeof(num_buf), "%g", d);
            cork_buffer_write_bytes(ser->output, num_buf, strlen(num_buf));
            break;
        }
        case CORK_FIELD_BOOL:
            cork_buffer_write_bytes(ser->output, fv->value.varint_val ? "true" : "false", fv->value.varint_val ? 4 : 5);
            break;
        case CORK_FIELD_STRING:
            cork_serializer_write_string_escaped(ser, (const char *)fv->value.bytes.data, fv->value.bytes.data_len);
            break;
        case CORK_FIELD_BYTES:
            cork_buffer_write_byte(ser->output, '"');
            for (uint32_t i = 0; i < fv->value.bytes.data_len && i < ser->opts.max_string_length; i++) {
                char hex[4];
                snprintf(hex, sizeof(hex), "\\x%02x", ((const uint8_t *)fv->value.bytes.data)[i]);
                cork_buffer_write_bytes(ser->output, hex, 4);
            }
            cork_buffer_write_byte(ser->output, '"');
            break;
        case CORK_FIELD_RESOURCE:
            cork_buffer_write_bytes(ser->output, "\"<resource>\"", 11);
            break;
        default:
            cork_buffer_write_bytes(ser->output, "null", 4);
            break;
    }
    return CORK_OK;
}

cork_status cork_serialize_field(cork_serializer *ser, const cork_field_value *fv) {
    if (ser->opts.format == CORK_SERIALIZE_JSON) {
        return cork_serialize_field_json(ser, fv);
    }
    return cork_encode_field(ser->output, fv);
}

cork_status cork_serialize_message(cork_serializer *ser, const cork_message *msg) {
    if (ser->opts.format == CORK_SERIALIZE_JSON) {
        cork_buffer_write_byte(ser->output, '{');
        ser->indent_level++;
        ser->needs_separator = false;

        for (uint32_t i = 0; i < msg->field_count; i++) {
            cork_serialize_field_json(ser, &msg->fields[i]);
        }

        ser->indent_level--;
        if (ser->opts.pretty_print) {
            cork_serializer_newline(ser);
        }
        cork_buffer_write_byte(ser->output, '}');
        if (ser->opts.null_terminated) {
            cork_buffer_write_byte(ser->output, '\0');
        }
        return CORK_OK;
    }

    return cork_encode_message(msg, ser->output);
}

cork_status cork_serialize_ast(cork_serializer *ser, const cork_ast *ast) {
    cork_buffer_write_bytes(ser->output, "{\"ast\":{", 8);
    ser->indent_level++;

    for (uint32_t i = 0; i < ast->root->child_count; i++) {
        cork_ast_node *child = ast->root->children[i];
        if (i > 0) cork_buffer_write_byte(ser->output, ',');
        char buf[64];
        snprintf(buf, sizeof(buf), "\"%u\":{\"type\":%u}", child->field_number, child->type);
        cork_buffer_write_bytes(ser->output, buf, strlen(buf));
    }

    ser->indent_level--;
    cork_buffer_write_byte(ser->output, '}');
    cork_buffer_write_byte(ser->output, '}');
    return CORK_OK;
}

cork_status cork_serialize_debug(cork_serializer *ser, const cork_message *msg) {
    char buf[256];
    snprintf(buf, sizeof(buf), "Message(%u fields):\n", msg->field_count);
    cork_buffer_write_bytes(ser->output, buf, strlen(buf));

    for (uint32_t i = 0; i < msg->field_count; i++) {
        cork_field_value *fv = &msg->fields[i];
        snprintf(buf, sizeof(buf), "  [%u] Field %u type=%u wire=%u len=%u\n",
                 i, fv->field_number, fv->field_type, fv->wire_type, fv->length);
        cork_buffer_write_bytes(ser->output, buf, strlen(buf));
    }
    return CORK_OK;
}

cork_status cork_serialize_binary(cork_serializer *ser, const cork_message *msg) {
    return cork_encode_message(msg, ser->output);
}

cork_status cork_serialize_hex(cork_serializer *ser, const void *data, uint32_t len) {
    const uint8_t *bytes = (const uint8_t *)data;
    for (uint32_t i = 0; i < len; i++) {
        char hex[4];
        snprintf(hex, sizeof(hex), "%02x ", bytes[i]);
        cork_buffer_write_bytes(ser->output, hex, 3);
        if ((i + 1) % 16 == 0) {
            cork_buffer_write_byte(ser->output, '\n');
        }
    }
    cork_buffer_write_byte(ser->output, '\n');
    return CORK_OK;
}

cork_status cork_serialize_json_value(cork_serializer *ser, const cork_field_value *fv) {
    char buf[128];
    switch (fv->field_type) {
        case CORK_FIELD_INT32:
        case CORK_FIELD_INT64:
        case CORK_FIELD_ENUM:
            cork_snprintf(buf, sizeof(buf), "%lld", (long long)(int64_t)fv->value.varint_val);
            cork_buffer_write_string(ser->output, buf);
            break;
        case CORK_FIELD_UINT32:
        case CORK_FIELD_UINT64:
            cork_snprintf(buf, sizeof(buf), "%llu", (unsigned long long)fv->value.varint_val);
            cork_buffer_write_string(ser->output, buf);
            break;
        case CORK_FIELD_FLOAT: {
            float f; memcpy(&f, &fv->value.fixed32_val, 4);
            cork_snprintf(buf, sizeof(buf), "%g", (double)f);
            cork_buffer_write_string(ser->output, buf);
            break;
        }
        case CORK_FIELD_DOUBLE: {
            double d; memcpy(&d, &fv->value.fixed64_val, 8);
            cork_snprintf(buf, sizeof(buf), "%g", d);
            cork_buffer_write_string(ser->output, buf);
            break;
        }
        case CORK_FIELD_BOOL:
            cork_buffer_write_string(ser->output, fv->value.varint_val ? "true" : "false");
            break;
        case CORK_FIELD_STRING:
            cork_buffer_write_byte(ser->output, '"');
            for (uint32_t i = 0; i < fv->value.bytes.data_len; i++) {
                char c = ((const char *)fv->value.bytes.data)[i];
                if (c == '"' || c == '\\') { cork_buffer_write_byte(ser->output, '\\'); cork_buffer_write_byte(ser->output, (uint8_t)c); }
                else if (c >= 0x20) cork_buffer_write_byte(ser->output, (uint8_t)c);
            }
            cork_buffer_write_byte(ser->output, '"');
            break;
        case CORK_FIELD_BYTES:
            cork_buffer_write_string(ser->output, "\"<bytes>\"");
            break;
        case CORK_FIELD_RESOURCE:
            cork_snprintf(buf, sizeof(buf), "{\"res_id\":%llu}", (unsigned long long)fv->value.varint_val);
            cork_buffer_write_string(ser->output, buf);
            break;
        default:
            cork_buffer_write_string(ser->output, "null");
            break;
    }
    return CORK_OK;
}

cork_status cork_serialize_json_message(cork_serializer *ser, const cork_message *msg) {
    cork_buffer_write_byte(ser->output, '{');
    for (uint32_t i = 0; i < msg->field_count; i++) {
        if (i > 0) cork_buffer_write_byte(ser->output, ',');
        char buf[32];
        cork_snprintf(buf, sizeof(buf), "\"%u\":", msg->fields[i].field_number);
        cork_buffer_write_string(ser->output, buf);
        if (msg->fields[i].field_type == CORK_FIELD_MESSAGE) {
            cork_message sub_msg;
            cork_buffer sub_pool;
            cork_buffer_init(&sub_pool);
            cork_message_init(&sub_msg, &sub_pool);
            cork_buffer_write_byte(ser->output, '{');
            cork_buffer_write_byte(ser->output, '}');
            cork_message_destroy(&sub_msg);
            cork_buffer_destroy(&sub_pool);
        } else {
            cork_serialize_json_value(ser, &msg->fields[i]);
        }
    }
    cork_buffer_write_byte(ser->output, '}');
    return CORK_OK;
}

cork_status cork_serialize_proto(cork_serializer *ser, const cork_message *msg) {
    char buf[256];
    for (uint32_t i = 0; i < msg->field_count; i++) {
        cork_field_value *fv = &msg->fields[i];
        cork_snprintf(buf, sizeof(buf), "field_%u: ", fv->field_number);
        cork_buffer_write_string(ser->output, buf);
        switch (fv->field_type) {
            case CORK_FIELD_INT32: case CORK_FIELD_INT64:
                cork_snprintf(buf, sizeof(buf), "%lld\n", (long long)(int64_t)fv->value.varint_val);
                break;
            case CORK_FIELD_STRING:
                cork_buffer_write_byte(ser->output, '"');
                cork_buffer_write_bytes(ser->output, fv->value.bytes.data, fv->value.bytes.data_len);
                cork_buffer_write_string(ser->output, "\"\n");
                continue;
            case CORK_FIELD_BOOL:
                cork_buffer_write_string(ser->output, fv->value.varint_val ? "true\n" : "false\n");
                continue;
            default:
                cork_snprintf(buf, sizeof(buf), "%llu\n", (unsigned long long)fv->value.varint_val);
                break;
        }
        cork_buffer_write_string(ser->output, buf);
    }
    return CORK_OK;
}

cork_status cork_serialize_xml(cork_serializer *ser, const cork_message *msg, const char *root_name) {
    if (!root_name) root_name = "message";
    char buf[256];
    cork_snprintf(buf, sizeof(buf), "<%s>", root_name);
    cork_buffer_write_string(ser->output, buf);
    for (uint32_t i = 0; i < msg->field_count; i++) {
        cork_field_value *fv = &msg->fields[i];
        cork_snprintf(buf, sizeof(buf), "<field id=\"%u\" type=\"%u\">", fv->field_number, fv->field_type);
        cork_buffer_write_string(ser->output, buf);
        char val[64];
        cork_snprintf(val, sizeof(val), "%llu", (unsigned long long)fv->value.varint_val);
        cork_buffer_write_string(ser->output, val);
        cork_buffer_write_string(ser->output, "</field>");
    }
    cork_snprintf(buf, sizeof(buf), "</%s>", root_name);
    cork_buffer_write_string(ser->output, buf);
    return CORK_OK;
}

void cork_serializer_set_indent(cork_serializer *ser, uint32_t indent) {
    ser->indent_level = indent;
}

uint32_t cork_serializer_get_indent(const cork_serializer *ser) {
    return ser->indent_level;
}

cork_status cork_serializer_flush(cork_serializer *ser) {
    (void)ser;
    return CORK_OK;
}



/* end of serializer.c */
