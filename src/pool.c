#include "cork/pool.h"
#include <stdlib.h>
#include <string.h>

cork_status cork_pool_init(cork_pool *pool) {
    memset(pool, 0, sizeof(*pool));
    pool->alignment = 8;
    return CORK_OK;
}

void cork_pool_destroy(cork_pool *pool) {
    cork_pool_block *block = pool->blocks;
    while (block) {
        cork_pool_block *next = block->next;
        free(block->data);
        free(block);
        block = next;
    }
    pool->blocks = NULL;
    pool->current = NULL;
    pool->block_count = 0;
    pool->total_allocated = 0;
    pool->total_used = 0;
}

static cork_pool_block *cork_pool_new_block(cork_pool *pool, uint32_t min_size) {
    uint32_t block_size = CORK_POOL_BLOCK_SIZE;
    while (block_size < min_size) block_size *= 2;

    cork_pool_block *block = (cork_pool_block *)calloc(1, sizeof(cork_pool_block));
    if (!block) return NULL;

    block->data = (uint8_t *)malloc(block_size);
    if (!block->data) {
        free(block);
        return NULL;
    }

    block->size = block_size;
    block->used = 0;
    block->next = NULL;

    if (pool->current) {
        pool->current->next = block;
    } else {
        pool->blocks = block;
    }
    pool->current = block;
    pool->block_count++;
    pool->total_allocated += block_size;

    return block;
}

void *cork_pool_alloc(cork_pool *pool, uint32_t size) {
    if (size == 0) size = 1;

    uint32_t aligned = size;
    uint32_t align_mask = pool->alignment - 1;
    if (aligned & align_mask) {
        aligned = (aligned + align_mask) & ~align_mask;
    }

    if (!pool->current || pool->current->used + aligned > pool->current->size) {
        if (!cork_pool_new_block(pool, aligned)) return NULL;
    }

    void *ptr = pool->current->data + pool->current->used;
    pool->current->used += aligned;
    pool->total_used += aligned;
    return ptr;
}

void *cork_pool_alloc_zero(cork_pool *pool, uint32_t size) {
    void *ptr = cork_pool_alloc(pool, size);
    if (ptr) memset(ptr, 0, size);
    return ptr;
}

void *cork_pool_dup(cork_pool *pool, const void *data, uint32_t size) {
    void *ptr = cork_pool_alloc(pool, size);
    if (ptr && data) memcpy(ptr, data, size);
    return ptr;
}

char *cork_pool_strdup(cork_pool *pool, const char *str) {
    if (!str) return NULL;
    uint32_t len = (uint32_t)strlen(str);
    return (char *)cork_pool_dup(pool, str, len + 1);
}

char *cork_pool_strndup(cork_pool *pool, const char *str, uint32_t n) {
    if (!str) return NULL;
    uint32_t len = (uint32_t)strlen(str);
    if (len > n) len = n;
    char *ptr = (char *)cork_pool_alloc(pool, len + 1);
    if (ptr) {
        memcpy(ptr, str, len);
        ptr[len] = '\0';
    }
    return ptr;
}

cork_pool_marker cork_pool_mark(cork_pool *pool) {
    cork_pool_marker marker;
    marker.block = pool->current;
    marker.offset = pool->current ? pool->current->used : 0;
    return marker;
}

void cork_pool_rewind(cork_pool *pool, cork_pool_marker marker) {
    if (!marker.block) return;
    cork_pool_block *block = marker.block;
    block->used = marker.offset;

    cork_pool_block *to_free = block->next;
    block->next = NULL;
    pool->current = block;

    while (to_free) {
        cork_pool_block *next = to_free->next;
        pool->total_allocated -= to_free->size;
        pool->block_count--;
        free(to_free->data);
        free(to_free);
        to_free = next;
    }

    pool->total_used = 0;
    block = pool->blocks;
    while (block) {
        pool->total_used += block->used;
        block = block->next;
    }
}

uint32_t cork_pool_available(const cork_pool *pool) {
    if (!pool->current) return 0;
    return pool->current->size - pool->current->used;
}

void cork_pool_reset(cork_pool *pool) {
    cork_pool_block *block = pool->blocks;
    while (block) {
        block->used = 0;
        block = block->next;
    }
    pool->current = pool->blocks;
    pool->total_used = 0;
}

void cork_pool_stats(const cork_pool *pool, uint32_t *blocks, uint32_t *allocated, uint32_t *used) {
    if (blocks) *blocks = pool->block_count;
    if (allocated) *allocated = pool->total_allocated;
    if (used) *used = pool->total_used;
}

uint32_t cork_pool_defragment(cork_pool *pool) {
    uint32_t saved = 0;
    cork_pool_block *block = pool->blocks;
    while (block) {
        if (block->used == 0) {
            saved += block->size;
        }
        block = block->next;
    }
    return saved;
}

bool cork_pool_contains(const cork_pool *pool, const void *ptr) {
    cork_pool_block *block = pool->blocks;
    while (block) {
        uint8_t *start = block->data;
        uint8_t *end = block->data + block->used;
        if ((uint8_t *)ptr >= start && (uint8_t *)ptr < end) return true;
        block = block->next;
    }
    return false;
}

void *cork_pool_alloc_aligned(cork_pool *pool, uint32_t size, uint32_t alignment) {
    uint32_t saved_alignment = pool->alignment;
    pool->alignment = alignment;
    void *ptr = cork_pool_alloc(pool, size);
    pool->alignment = saved_alignment;
    return ptr;
}

uint32_t cork_pool_block_count(const cork_pool *pool) {
    return pool->block_count;
}

uint32_t cork_pool_total_allocated(const cork_pool *pool) {
    return pool->total_allocated;
}

uint32_t cork_pool_total_used(const cork_pool *pool) {
    return pool->total_used;
}

uint32_t cork_pool_trim(cork_pool *pool) {
    uint32_t freed = 0;
    cork_pool_block **pp = &pool->blocks;
    while (*pp) {
        cork_pool_block *block = *pp;
        if (block->used == 0 && block != pool->current) {
            *pp = block->next;
            freed += block->size;
            pool->total_allocated -= block->size;
            pool->block_count--;
            free(block->data);
            free(block);
        } else {
            pp = &block->next;
        }
    }
    return freed;
}

cork_status cork_pool_set_alignment(cork_pool *pool, uint32_t alignment) {
    if (alignment < 1 || alignment > 256) return CORK_ERR_INVALID;
    pool->alignment = alignment;
    return CORK_OK;
}

uint32_t cork_pool_get_alignment(const cork_pool *pool) {
    return pool->alignment;
}

void cork_pool_rewind_all(cork_pool *pool) {
    cork_pool_block *block = pool->blocks;
    while (block) {
        block->used = 0;
        block = block->next;
    }
    pool->current = pool->blocks;
    pool->total_used = 0;
}

void *cork_pool_calloc(cork_pool *pool, uint32_t nmemb, uint32_t size) {
    return cork_pool_alloc_zero(pool, nmemb * size);
}

char *cork_pool_strdup_cstr(cork_pool *pool, const char *str) {
    return cork_pool_strdup(pool, str);
}

uint32_t cork_pool_usage(const cork_pool *pool) {
    return pool->total_used;
}

uint32_t cork_pool_capacity(const cork_pool *pool) {
    return pool->total_allocated;
}

cork_status cork_pool_grow(cork_pool *pool, uint32_t min_extra) {
    if (!cork_pool_new_block(pool, min_extra)) return CORK_ERR_NOMEM;
    return CORK_OK;
}

bool cork_pool_has_block(const cork_pool *pool, const void *ptr) {
    return cork_pool_contains(pool, ptr);
}

void cork_pool_free_all(cork_pool *pool) {
    cork_pool_destroy(pool);
    cork_pool_init(pool);
}

cork_status cork_pool_set_block_size(cork_pool *pool, uint32_t block_size) {
    if (block_size < 64) return CORK_ERR_INVALID;
    pool->block_size = block_size;
    return CORK_OK;
}

uint32_t cork_pool_get_block_size(const cork_pool *pool) {
    return pool->block_size;
}



/* end of pool.c */
