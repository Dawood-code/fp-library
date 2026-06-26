#include "cork/resource.h"
#include "cork/buffer.h"
#include "cork/session.h"
#include <stdlib.h>
#include <string.h>

cork_status cork_resource_create(cork_resource **out, uint32_t res_type, const void *data, uint32_t size) {
    cork_resource *res = (cork_resource *)calloc(1, sizeof(cork_resource));
    if (!res) return CORK_ERR_NOMEM;

    res->data = (uint8_t *)malloc(size ? size : 1);
    if (!res->data && size) {
        free(res);
        return CORK_ERR_NOMEM;
    }

    if (size > 0) {
        memcpy(res->data, data, size);
    }

    res->res_type = res_type;
    res->size = size;
    res->ref_count = 1;
    res->flags = 0;
    res->resource_id = 0;
    res->owner_id = 0;
    res->shared = false;

    *out = res;
    return CORK_OK;
}

cork_status cork_resource_create_empty(cork_resource **out, uint32_t res_type, uint32_t size) {
    cork_resource *res = (cork_resource *)calloc(1, sizeof(cork_resource));
    if (!res) return CORK_ERR_NOMEM;

    res->data = (uint8_t *)calloc(1, size ? size : 1);
    if (!res->data && size) {
        free(res);
        return CORK_ERR_NOMEM;
    }

    res->res_type = res_type;
    res->size = size;
    res->ref_count = 1;
    res->resource_id = 0;
    res->owner_id = 0;
    res->shared = false;

    *out = res;
    return CORK_OK;
}

void cork_resource_retain(cork_resource *res) {
    if (res) {
        res->ref_count++;
    }
}

void cork_resource_release(cork_resource *res) {
    if (!res) return;
    if (res->ref_count == 0) return;
    res->ref_count--;
    if (res->ref_count == 0) {
        free(res->data);
        free(res);
    }
}

cork_status cork_resource_resize(cork_resource *res, uint32_t new_size) {
    uint8_t *new_data = (uint8_t *)realloc(res->data, new_size);
    if (!new_data && new_size) return CORK_ERR_NOMEM;
    res->data = new_data;
    res->size = new_size;
    return CORK_OK;
}

cork_status cork_resource_copy_data(cork_resource *res, const void *data, uint32_t size) {
    cork_status status = cork_resource_resize(res, size);
    if (status != CORK_OK) return status;
    if (size > 0) {
        memcpy(res->data, data, size);
    }
    return CORK_OK;
}

cork_status cork_resource_serialize(const cork_resource *res, cork_buffer *buf) {
    cork_status status = cork_buffer_write_uint32(buf, res->res_type);
    if (status != CORK_OK) return status;
    status = cork_buffer_write_uint32(buf, res->size);
    if (status != CORK_OK) return status;
    status = cork_buffer_write_uint32(buf, res->flags);
    if (status != CORK_OK) return status;
    return cork_buffer_write_bytes(buf, res->data, res->size);
}

const uint8_t *cork_resource_data(const cork_resource *res) {
    return res->data;
}

cork_status cork_resource_reset(cork_resource *res) {
    if (!res) return CORK_ERR_INVALID;
    memset(res->data, 0, res->size);
    return CORK_OK;
}

uint32_t cork_resource_get_type_code(const cork_resource *res) {
    return res ? res->res_type : 0;
}

uint32_t cork_resource_size(const cork_resource *res) {
    return res ? res->size : 0;
}

uint32_t cork_resource_refcount(const cork_resource *res) {
    return res ? res->ref_count : 0;
}

bool cork_resource_is_shared(const cork_resource *res) {
    return res ? res->shared : false;
}

cork_resource_id cork_resource_get_id(const cork_resource *res) {
    return res ? res->resource_id : 0;
}

cork_session_id cork_resource_owner(const cork_resource *res) {
    return res ? res->owner_id : 0;
}

cork_status cork_resource_set_flags(cork_resource *res, uint32_t flags) {
    if (!res) return CORK_ERR_INVALID;
    res->flags = flags;
    return CORK_OK;
}

uint32_t cork_resource_get_flags(const cork_resource *res) {
    return res ? res->flags : 0;
}

cork_status cork_resource_compare(const cork_resource *a, const cork_resource *b, int *result) {
    if (!a || !b || !result) return CORK_ERR_INVALID;
    if (a->size != b->size) { *result = a->size < b->size ? -1 : 1; return CORK_OK; }
    *result = memcmp(a->data, b->data, a->size);
    return CORK_OK;
}

cork_status cork_resource_append(cork_resource *res, const void *data, uint32_t size) {
    if (!res) return CORK_ERR_INVALID;
    uint32_t old_size = res->size;
    cork_status status = cork_resource_resize(res, old_size + size);
    if (status != CORK_OK) return status;
    if (data && size > 0) memcpy(res->data + old_size, data, size);
    return CORK_OK;
}

cork_status cork_resource_slice(const cork_resource *res, uint32_t offset, uint32_t size, cork_resource **out) {
    if (!res || !out) return CORK_ERR_INVALID;
    if (offset + size > res->size) return CORK_ERR_BOUNDS;
    return cork_resource_create(out, res->res_type, res->data + offset, size);
}

cork_status cork_resource_encrypt(cork_resource *res, uint32_t key) {
    if (!res || !res->data) return CORK_ERR_INVALID;
    for (uint32_t i = 0; i < res->size; i++) {
        res->data[i] ^= (uint8_t)(key >> (i % 4) * 8);
    }
    res->flags |= 0x80;
    return CORK_OK;
}

cork_status cork_resource_decrypt(cork_resource *res, uint32_t key) {
    return cork_resource_encrypt(res, key);
}

bool cork_resource_is_valid(const cork_resource *res) {
    return res && res->data && res->size > 0;
}

cork_resource *cork_resource_find(const cork_session *session, cork_resource_id rid) {
    for (uint32_t i = 0; i < session->resource_count; i++) {
        if (session->resources[i] && session->resources[i]->resource_id == rid)
            return session->resources[i];
    }
    return NULL;
}

cork_status cork_resource_update(cork_resource *res, const void *data, uint32_t size) {
    if (!res) return CORK_ERR_INVALID;
    res->size = size;
    if (res->data) free(res->data);
    res->data = NULL;
    if (size > 0) {
        res->data = (uint8_t *)malloc(size);
        if (!res->data) return CORK_ERR_NOMEM;
        if (data) memcpy(res->data, data, size);
    }
    return CORK_OK;
}

cork_status cork_resource_lock(cork_resource *res) {
    if (!res) return CORK_ERR_INVALID;
    res->lock_count++;
    return CORK_OK;
}

cork_status cork_resource_unlock(cork_resource *res) {
    if (!res || res->lock_count == 0) return CORK_ERR_INVALID;
    res->lock_count--;
    return CORK_OK;
}

bool cork_resource_is_locked(const cork_resource *res) {
    return res && res->lock_count > 0;
}

uint32_t cork_resource_lock_count(const cork_resource *res) {
    return res ? res->lock_count : 0;
}

cork_status cork_resource_set_type(cork_resource *res, uint32_t res_type) {
    if (!res) return CORK_ERR_INVALID;
    res->res_type = res_type;
    return CORK_OK;
}

uint32_t cork_resource_get_type(const cork_resource *res) {
    return res ? res->res_type : 0;
}

cork_status cork_resource_set_metadata(cork_resource *res, uint32_t flags) {
    if (!res) return CORK_ERR_INVALID;
    res->flags = flags;
    return CORK_OK;
}

uint32_t cork_resource_get_metadata(const cork_resource *res) {
    return res ? res->flags : 0;
}

cork_session_id cork_resource_get_session(const cork_resource *res) {
    return res ? res->session_id : 0;
}

cork_status cork_resource_encrypt_xor(cork_resource *res, uint32_t key) {
    return cork_resource_encrypt(res, key);
}

cork_status cork_resource_decrypt_xor(cork_resource *res, uint32_t key) {
    return cork_resource_decrypt(res, key);
}

static uint32_t cork_resource_calculate_checksum(const uint8_t *data, uint32_t size) {
    uint32_t hash = 5381;
    for (uint32_t i = 0; i < size; i++) {
        hash = ((hash << 5) + hash) + data[i];
    }
    return hash;
}

cork_status cork_resource_checksum(const cork_resource *res, uint32_t *checksum) {
    if (!res || !checksum) return CORK_ERR_INVALID;
    *checksum = cork_resource_calculate_checksum(res->data, res->size);
    return CORK_OK;
}

cork_status cork_resource_clone(const cork_resource *src, cork_resource **dst) {
    if (!src || !dst) return CORK_ERR_INVALID;
    return cork_resource_create(dst, src->res_type, src->data, src->size);
}

cork_status cork_resource_move(cork_resource *dst, cork_resource *src) {
    if (!dst || !src) return CORK_ERR_INVALID;
    if (dst->data) free(dst->data);
    *dst = *src;
    memset(src, 0, sizeof(cork_resource));
    return CORK_OK;
}

bool cork_resource_equals(const cork_resource *a, const cork_resource *b) {
    if (!a || !b) return false;
    if (a->size != b->size) return false;
    return memcmp(a->data, b->data, a->size) == 0;
}

bool cork_resource_is_empty(const cork_resource *res) {
    return !res || res->size == 0;
}

cork_status cork_resource_alloc(cork_resource *res, uint32_t size) {
    if (!res) return CORK_ERR_INVALID;
    res->data = (uint8_t *)realloc(res->data, size);
    if (!res->data) return CORK_ERR_NOMEM;
    res->size = size;
    return CORK_OK;
}

cork_status cork_resource_zero(cork_resource *res) {
    if (!res || !res->data) return CORK_ERR_INVALID;
    memset(res->data, 0, res->size);
    return CORK_OK;
}



/* end of resource.c */
