#ifndef CORK_REGISTRY_H
#define CORK_REGISTRY_H

#include "cork/types.h"
#include "cork/schema.h"
#include "cork/message.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CORK_REGISTRY_MAX_TYPES 256
#define CORK_REGISTRY_MAX_HANDLERS 128

typedef struct cork_type_handler cork_type_handler;

typedef cork_status (*cork_field_handler_fn)(cork_reader *rd, cork_message *msg, void *userdata);
typedef cork_status (*cork_encoder_fn)(const cork_message *msg, cork_buffer *out, void *userdata);
typedef cork_status (*cork_validator_fn)(const cork_field_value *fv, void *userdata);
typedef cork_status (*cork_registry_foreach_fn)(uint32_t type_id, cork_type_handler *handler, void *userdata);

typedef struct cork_type_handler {
    uint32_t type_id;
    char type_name[64];
    cork_field_handler_fn decoder;
    cork_encoder_fn encoder;
    cork_validator_fn validator;
    void *userdata;
    uint32_t ref_count;
} cork_type_handler;

typedef struct cork_registry_entry {
    uint32_t type_id;
    cork_type_handler *handler;
    bool builtin;
} cork_registry_entry;

typedef struct cork_registry {
    cork_registry_entry entries[CORK_REGISTRY_MAX_TYPES];
    uint32_t entry_count;
    cork_schema *schema;
    uint32_t next_type_id;
} cork_registry;

cork_status cork_registry_init(cork_registry *reg);
void cork_registry_destroy(cork_registry *reg);
cork_status cork_registry_register(cork_registry *reg, uint32_t type_id, const char *name, cork_field_handler_fn decoder, cork_encoder_fn encoder);
cork_status cork_registry_register_builtin(cork_registry *reg);
cork_type_handler *cork_registry_lookup(const cork_registry *reg, uint32_t type_id);
cork_type_handler *cork_registry_lookup_by_name(const cork_registry *reg, const char *name);
cork_status cork_registry_set_validator(cork_registry *reg, uint32_t type_id, cork_validator_fn validator);
cork_status cork_registry_remove(cork_registry *reg, uint32_t type_id);
uint32_t cork_registry_count(const cork_registry *reg);
cork_status cork_registry_foreach(const cork_registry *reg, cork_registry_foreach_fn cb, void *userdata);
void cork_registry_clear(cork_registry *reg);
uint32_t cork_registry_next_type_id(const cork_registry *reg);
cork_status cork_registry_register_handler(cork_registry *reg, cork_type_handler *handler);
bool cork_registry_contains(const cork_registry *reg, uint32_t type_id);
cork_status cork_registry_merge(cork_registry *reg, const cork_registry *other);
cork_registry_entry *cork_registry_get_entry(const cork_registry *reg, uint32_t index);
uint32_t cork_registry_count_by_prefix(const cork_registry *reg, const char *prefix);
cork_status cork_registry_unregister(cork_registry *reg, uint32_t type_id);
bool cork_registry_has_handler(const cork_registry *reg, uint32_t type_id);
cork_status cork_registry_invoke_decoder(const cork_registry *reg, uint32_t type_id, cork_reader *rd, cork_message *msg);
cork_status cork_registry_invoke_encoder(const cork_registry *reg, uint32_t type_id, const cork_message *msg, cork_buffer *out);
cork_status cork_registry_invoke_validator(const cork_registry *reg, uint32_t type_id, const cork_field_value *fv);
cork_status cork_registry_set_userdata(cork_registry *reg, uint32_t type_id, void *userdata);
void *cork_registry_get_userdata(const cork_registry *reg, uint32_t type_id);
cork_status cork_registry_type_name(const cork_registry *reg, uint32_t type_id, char *buf, uint32_t len);

#ifdef __cplusplus
}
#endif

#endif



/* end of registry.h */
