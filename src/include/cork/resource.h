#ifndef CORK_RESOURCE_H
#define CORK_RESOURCE_H

#include "cork/types.h"
#include "cork/buffer.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct cork_session cork_session;

typedef struct cork_resource {
    uint32_t res_type;
    uint32_t size;
    uint8_t *data;
    uint32_t ref_count;
    uint32_t flags;
    cork_resource_id resource_id;
    cork_session_id owner_id;
    bool shared;
    uint32_t lock_count;
    cork_session_id session_id;
} cork_resource;

cork_status cork_resource_create(cork_resource **out, uint32_t res_type, const void *data, uint32_t size);
cork_status cork_resource_create_empty(cork_resource **out, uint32_t res_type, uint32_t size);
void cork_resource_retain(cork_resource *res);
void cork_resource_release(cork_resource *res);
cork_status cork_resource_resize(cork_resource *res, uint32_t new_size);
cork_status cork_resource_copy_data(cork_resource *res, const void *data, uint32_t size);
cork_status cork_resource_serialize(const cork_resource *res, cork_buffer *buf);
const uint8_t *cork_resource_data(const cork_resource *res);

cork_status cork_resource_reset(cork_resource *res);
uint32_t cork_resource_get_type_code(const cork_resource *res);
uint32_t cork_resource_size(const cork_resource *res);
uint32_t cork_resource_refcount(const cork_resource *res);
bool cork_resource_is_shared(const cork_resource *res);
cork_resource_id cork_resource_get_id(const cork_resource *res);
cork_session_id cork_resource_owner(const cork_resource *res);
cork_status cork_resource_set_flags(cork_resource *res, uint32_t flags);
uint32_t cork_resource_get_flags(const cork_resource *res);
cork_status cork_resource_compare(const cork_resource *a, const cork_resource *b, int *result);
cork_status cork_resource_append(cork_resource *res, const void *data, uint32_t size);
cork_status cork_resource_slice(const cork_resource *res, uint32_t offset, uint32_t size, cork_resource **out);
cork_status cork_resource_encrypt(cork_resource *res, uint32_t key);
cork_status cork_resource_decrypt(cork_resource *res, uint32_t key);
bool cork_resource_is_valid(const cork_resource *res);
cork_resource *cork_resource_find(const cork_session *session, cork_resource_id rid);
cork_status cork_resource_update(cork_resource *res, const void *data, uint32_t size);
cork_status cork_resource_lock(cork_resource *res);
cork_status cork_resource_unlock(cork_resource *res);
bool cork_resource_is_locked(const cork_resource *res);
uint32_t cork_resource_lock_count(const cork_resource *res);
cork_status cork_resource_set_type(cork_resource *res, uint32_t res_type);
uint32_t cork_resource_get_type(const cork_resource *res);
cork_status cork_resource_set_metadata(cork_resource *res, uint32_t flags);
uint32_t cork_resource_get_metadata(const cork_resource *res);
cork_resource_id cork_resource_get_id(const cork_resource *res);
cork_session_id cork_resource_get_session(const cork_resource *res);
cork_status cork_resource_encrypt_xor(cork_resource *res, uint32_t key);
cork_status cork_resource_decrypt_xor(cork_resource *res, uint32_t key);
cork_status cork_resource_checksum(const cork_resource *res, uint32_t *checksum);

#ifdef __cplusplus
}
#endif

#endif
bool cork_resource_is_empty(const cork_resource *res);
cork_status cork_resource_alloc(cork_resource *res, uint32_t size);
cork_status cork_resource_zero(cork_resource *res);
cork_status cork_resource_clone(const cork_resource *src, cork_resource **dst);
cork_status cork_resource_move(cork_resource *dst, cork_resource *src);
bool cork_resource_equals(const cork_resource *a, const cork_resource *b);



/* end of resource.h */
