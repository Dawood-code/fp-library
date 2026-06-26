#ifndef CORK_POOL_H
#define CORK_POOL_H

#include "cork/types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CORK_POOL_BLOCK_SIZE 65536
#define CORK_POOL_MAX_BLOCKS 1024

typedef struct cork_pool_block {
    uint8_t *data;
    uint32_t size;
    uint32_t used;
    struct cork_pool_block *next;
} cork_pool_block;

typedef struct cork_pool {
    cork_pool_block *blocks;
    cork_pool_block *current;
    uint32_t block_count;
    uint32_t total_allocated;
    uint32_t total_used;
    uint32_t alignment;
    uint32_t block_size;
} cork_pool;

typedef struct cork_pool_marker {
    cork_pool_block *block;
    uint32_t offset;
} cork_pool_marker;

cork_status cork_pool_init(cork_pool *pool);
void cork_pool_destroy(cork_pool *pool);
void *cork_pool_alloc(cork_pool *pool, uint32_t size);
void *cork_pool_alloc_zero(cork_pool *pool, uint32_t size);
void *cork_pool_dup(cork_pool *pool, const void *data, uint32_t size);
char *cork_pool_strdup(cork_pool *pool, const char *str);
char *cork_pool_strndup(cork_pool *pool, const char *str, uint32_t n);
cork_pool_marker cork_pool_mark(cork_pool *pool);
void cork_pool_rewind(cork_pool *pool, cork_pool_marker marker);
uint32_t cork_pool_available(const cork_pool *pool);
void cork_pool_reset(cork_pool *pool);
void cork_pool_stats(const cork_pool *pool, uint32_t *blocks, uint32_t *allocated, uint32_t *used);
uint32_t cork_pool_defragment(cork_pool *pool);
bool cork_pool_contains(const cork_pool *pool, const void *ptr);
void *cork_pool_alloc_aligned(cork_pool *pool, uint32_t size, uint32_t alignment);
uint32_t cork_pool_block_count(const cork_pool *pool);
uint32_t cork_pool_total_allocated(const cork_pool *pool);
uint32_t cork_pool_total_used(const cork_pool *pool);
uint32_t cork_pool_trim(cork_pool *pool);
cork_status cork_pool_set_alignment(cork_pool *pool, uint32_t alignment);
uint32_t cork_pool_get_alignment(const cork_pool *pool);
void cork_pool_rewind_all(cork_pool *pool);

#ifdef __cplusplus
}
#endif

#endif



/* end of pool.h */


