#include "cork/registry.h"
#include "cork/decoder.h"
#include "cork/validator.h"
#include <string.h>
#include <stdlib.h>

cork_status cork_registry_init(cork_registry *reg) {
    memset(reg, 0, sizeof(*reg));
    reg->next_type_id = 100;
    return CORK_OK;
}

void cork_registry_destroy(cork_registry *reg) {
    for (uint32_t i = 0; i < reg->entry_count; i++) {
        cork_registry_entry *entry = &reg->entries[i];
        if (entry->handler && !entry->builtin) {
            free(entry->handler);
        }
        entry->handler = NULL;
    }
    reg->entry_count = 0;
}

cork_status cork_registry_register(cork_registry *reg, uint32_t type_id, const char *name, cork_field_handler_fn decoder, cork_encoder_fn encoder) {
    if (reg->entry_count >= CORK_REGISTRY_MAX_TYPES) return CORK_ERR_OVERFLOW;

    for (uint32_t i = 0; i < reg->entry_count; i++) {
        if (reg->entries[i].type_id == type_id) return CORK_ERR_INVALID;
    }

    cork_registry_entry *entry = &reg->entries[reg->entry_count];
    entry->type_id = type_id;

    cork_type_handler *handler = (cork_type_handler *)calloc(1, sizeof(cork_type_handler));
    if (!handler) return CORK_ERR_NOMEM;

    handler->type_id = type_id;
    if (name) strncpy(handler->type_name, name, sizeof(handler->type_name) - 1);
    handler->decoder = decoder;
    handler->encoder = encoder;
    handler->validator = NULL;
    handler->userdata = NULL;
    handler->ref_count = 1;

    entry->handler = handler;
    entry->builtin = false;
    reg->entry_count++;

    if (type_id >= reg->next_type_id) reg->next_type_id = type_id + 1;
    return CORK_OK;
}

cork_status cork_registry_register_builtin(cork_registry *reg) {
    cork_status status;

    status = cork_registry_register(reg, CORK_FIELD_INT32, "int32", NULL, NULL);
    if (status != CORK_OK) return status;

    status = cork_registry_register(reg, CORK_FIELD_INT64, "int64", NULL, NULL);
    if (status != CORK_OK) return status;

    status = cork_registry_register(reg, CORK_FIELD_UINT32, "uint32", NULL, NULL);
    if (status != CORK_OK) return status;

    status = cork_registry_register(reg, CORK_FIELD_UINT64, "uint64", NULL, NULL);
    if (status != CORK_OK) return status;

    status = cork_registry_register(reg, CORK_FIELD_STRING, "string", NULL, NULL);
    if (status != CORK_OK) return status;

    status = cork_registry_register(reg, CORK_FIELD_BYTES, "bytes", NULL, NULL);
    if (status != CORK_OK) return status;

    status = cork_registry_register(reg, CORK_FIELD_MESSAGE, "message", NULL, NULL);
    if (status != CORK_OK) return status;

    status = cork_registry_register(reg, CORK_FIELD_BOOL, "bool", NULL, NULL);
    if (status != CORK_OK) return status;

    status = cork_registry_register(reg, CORK_FIELD_FLOAT, "float", NULL, NULL);
    if (status != CORK_OK) return status;

    status = cork_registry_register(reg, CORK_FIELD_DOUBLE, "double", NULL, NULL);
    if (status != CORK_OK) return status;

    status = cork_registry_register(reg, CORK_FIELD_ENUM, "enum", NULL, NULL);
    if (status != CORK_OK) return status;

    status = cork_registry_register(reg, CORK_FIELD_RESOURCE, "resource", NULL, NULL);
    if (status != CORK_OK) return status;

    for (uint32_t i = 0; i < reg->entry_count; i++) {
        reg->entries[i].builtin = true;
    }

    return CORK_OK;
}

cork_type_handler *cork_registry_lookup(const cork_registry *reg, uint32_t type_id) {
    for (uint32_t i = 0; i < reg->entry_count; i++) {
        if (reg->entries[i].type_id == type_id) {
            return reg->entries[i].handler;
        }
    }
    return NULL;
}

cork_type_handler *cork_registry_lookup_by_name(const cork_registry *reg, const char *name) {
    for (uint32_t i = 0; i < reg->entry_count; i++) {
        if (strcmp(reg->entries[i].handler->type_name, name) == 0) {
            return reg->entries[i].handler;
        }
    }
    return NULL;
}

cork_status cork_registry_set_validator(cork_registry *reg, uint32_t type_id, cork_validator_fn validator) {
    cork_type_handler *handler = cork_registry_lookup(reg, type_id);
    if (!handler) return CORK_ERR_NOT_FOUND;
    handler->validator = validator;
    return CORK_OK;
}

cork_status cork_registry_remove(cork_registry *reg, uint32_t type_id) {
    for (uint32_t i = 0; i < reg->entry_count; i++) {
        if (reg->entries[i].type_id == type_id) {
            if (!reg->entries[i].builtin) {
                free(reg->entries[i].handler);
            }
            reg->entries[i] = reg->entries[reg->entry_count - 1];
            reg->entry_count--;
            return CORK_OK;
        }
    }
    return CORK_ERR_NOT_FOUND;
}

uint32_t cork_registry_count(const cork_registry *reg) {
    return reg->entry_count;
}

cork_status cork_registry_foreach(const cork_registry *reg, cork_registry_foreach_fn cb, void *userdata) {
    for (uint32_t i = 0; i < reg->entry_count; i++) {
        cork_status status = cb(reg->entries[i].type_id, reg->entries[i].handler, userdata);
        if (status != CORK_OK) return status;
    }
    return CORK_OK;
}

void cork_registry_clear(cork_registry *reg) {
    cork_registry_destroy(reg);
    cork_registry_init(reg);
}

uint32_t cork_registry_next_type_id(const cork_registry *reg) {
    return reg->next_type_id;
}

cork_status cork_registry_register_handler(cork_registry *reg, cork_type_handler *handler) {
    return cork_registry_register(reg, handler->type_id, handler->type_name, handler->decoder, handler->encoder);
}

bool cork_registry_contains(const cork_registry *reg, uint32_t type_id) {
    return cork_registry_lookup(reg, type_id) != NULL;
}

cork_status cork_registry_merge(cork_registry *reg, const cork_registry *other) {
    for (uint32_t i = 0; i < other->entry_count; i++) {
        const cork_registry_entry *e = &other->entries[i];
        if (!cork_registry_contains(reg, e->type_id)) {
            cork_registry_register(reg, e->type_id, e->handler->type_name, e->handler->decoder, e->handler->encoder);
        }
    }
    return CORK_OK;
}

cork_registry_entry *cork_registry_get_entry(const cork_registry *reg, uint32_t index) {
    if (index >= reg->entry_count) return NULL;
    return (cork_registry_entry *)&reg->entries[index];
}

uint32_t cork_registry_count_by_prefix(const cork_registry *reg, const char *prefix) {
    uint32_t count = 0;
    uint32_t plen = prefix ? (uint32_t)strlen(prefix) : 0;
    for (uint32_t i = 0; i < reg->entry_count; i++) {
        if (plen == 0 || strncmp(reg->entries[i].handler->type_name, prefix, plen) == 0) {
            count++;
        }
    }
    return count;
}

cork_status cork_registry_unregister(cork_registry *reg, uint32_t type_id) {
    return cork_registry_remove(reg, type_id);
}

bool cork_registry_has_handler(const cork_registry *reg, uint32_t type_id) {
    cork_type_handler *h = cork_registry_lookup(reg, type_id);
    return h && h->decoder;
}

cork_status cork_registry_invoke_decoder(const cork_registry *reg, uint32_t type_id, cork_reader *rd, cork_message *msg) {
    cork_type_handler *h = cork_registry_lookup(reg, type_id);
    if (!h || !h->decoder) return CORK_ERR_NOT_FOUND;
    return h->decoder(rd, msg, h->userdata);
}

cork_status cork_registry_invoke_encoder(const cork_registry *reg, uint32_t type_id, const cork_message *msg, cork_buffer *out) {
    cork_type_handler *h = cork_registry_lookup(reg, type_id);
    if (!h || !h->encoder) return CORK_ERR_NOT_FOUND;
    return h->encoder(msg, out, h->userdata);
}

cork_status cork_registry_invoke_validator(const cork_registry *reg, uint32_t type_id, const cork_field_value *fv) {
    cork_type_handler *h = cork_registry_lookup(reg, type_id);
    if (!h || !h->validator) return CORK_OK;
    return h->validator(fv, h->userdata);
}

cork_status cork_registry_set_userdata(cork_registry *reg, uint32_t type_id, void *userdata) {
    cork_type_handler *h = cork_registry_lookup(reg, type_id);
    if (!h) return CORK_ERR_NOT_FOUND;
    h->userdata = userdata;
    return CORK_OK;
}

void *cork_registry_get_userdata(const cork_registry *reg, uint32_t type_id) {
    cork_type_handler *h = cork_registry_lookup(reg, type_id);
    return h ? h->userdata : NULL;
}

cork_status cork_registry_type_name(const cork_registry *reg, uint32_t type_id, char *buf, uint32_t len) {
    cork_type_handler *h = cork_registry_lookup(reg, type_id);
    if (!h) { if (len > 0) *buf = '\0'; return CORK_ERR_NOT_FOUND; }
    strncpy(buf, h->type_name, len - 1);
    buf[len - 1] = '\0';
    return CORK_OK;
}

cork_status cork_registry_register_type(cork_registry *reg, uint32_t type_id, uint32_t base_type, const char *name) {
    return cork_registry_register(reg, type_id, name, NULL, NULL);
}

uint32_t cork_registry_allocate_type_id(cork_registry *reg) {
    uint32_t id = reg->next_type_id;
    reg->next_type_id++;
    return id;
}

cork_status cork_registry_remove_by_name(cork_registry *reg, const char *name) {
    cork_type_handler *h = cork_registry_lookup_by_name(reg, name);
    if (!h) return CORK_ERR_NOT_FOUND;
    return cork_registry_remove(reg, h->type_id);
}

cork_status cork_registry_set_schema(cork_registry *reg, cork_schema *schema) {
    reg->schema = schema;
    return CORK_OK;
}

cork_schema *cork_registry_get_schema(const cork_registry *reg) {
    return reg->schema;
}

cork_status cork_registry_validate_all(const cork_registry *reg, cork_validation_context *ctx) {
    for (uint32_t i = 0; i < reg->entry_count; i++) {
        cork_type_handler *h = reg->entries[i].handler;
        if (h->validator) {
            cork_field_value fv;
            memset(&fv, 0, sizeof(fv));
            fv.field_number = reg->entries[i].type_id;
            cork_status status = h->validator(&fv, h->userdata);
            if (status != CORK_OK) return status;
        }
    }
    return CORK_OK;
}

cork_status cork_registry_import(cork_registry *reg, cork_reader *rd) {
    uint64_t count;
    cork_status status = cork_reader_read_varint(rd, &count);
    if (status != CORK_OK) return status;
    for (uint64_t i = 0; i < count; i++) {
        uint64_t tid;
        cork_reader_read_varint(rd, &tid);
        cork_registry_register(reg, (uint32_t)tid, "", NULL, NULL);
    }
    return CORK_OK;
}

cork_status cork_registry_export(const cork_registry *reg, cork_buffer *buf) {
    cork_buffer_write_varint(buf, reg->entry_count);
    for (uint32_t i = 0; i < reg->entry_count; i++) {
        cork_buffer_write_varint(buf, reg->entries[i].type_id);
        cork_buffer_write_varint(buf, (uint32_t)strlen(reg->entries[i].handler->type_name));
        cork_buffer_write_bytes(buf, reg->entries[i].handler->type_name, (uint32_t)strlen(reg->entries[i].handler->type_name));
    }
    return CORK_OK;
}

cork_status cork_registry_find_by_prefix(const cork_registry *reg, const char *prefix, uint32_t *results, uint32_t max_results, uint32_t *count) {
    uint32_t plen = prefix ? (uint32_t)strlen(prefix) : 0;
    uint32_t found = 0;
    for (uint32_t i = 0; i < reg->entry_count && found < max_results; i++) {
        if (plen == 0 || strncmp(reg->entries[i].handler->type_name, prefix, plen) == 0) {
            results[found] = reg->entries[i].type_id;
            found++;
        }
    }
    if (count) *count = found;
    return found > 0 ? CORK_OK : CORK_ERR_NOT_FOUND;
}



/* end of registry.c */
