#include "cork/resource.h"
#include "cork/buffer.h"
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
