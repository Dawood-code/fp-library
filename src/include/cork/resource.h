#ifndef CORK_RESOURCE_H
#define CORK_RESOURCE_H

#include "cork/types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct cork_resource {
    uint32_t res_type;
    uint32_t size;
    uint8_t *data;
    uint32_t ref_count;
    uint32_t flags;
    cork_resource_id resource_id;
    cork_session_id owner_id;
    bool shared;
} cork_resource;

cork_status cork_resource_create(cork_resource **out, uint32_t res_type, const void *data, uint32_t size);
cork_status cork_resource_create_empty(cork_resource **out, uint32_t res_type, uint32_t size);
void cork_resource_retain(cork_resource *res);
void cork_resource_release(cork_resource *res);
cork_status cork_resource_resize(cork_resource *res, uint32_t new_size);
cork_status cork_resource_copy_data(cork_resource *res, const void *data, uint32_t size);
cork_status cork_resource_serialize(const cork_resource *res, cork_buffer *buf);
const uint8_t *cork_resource_data(const cork_resource *res);

#ifdef __cplusplus
}
#endif

#endif
