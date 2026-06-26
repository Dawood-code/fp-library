#ifndef CORK_STRING_TABLE_H
#define CORK_STRING_TABLE_H

#include "cork/types.h"
#include "cork/pool.h"
#include "cork/buffer.h"
#include "cork/reader.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CORK_STRTAB_BUCKETS 256
#define CORK_STRTAB_MAX_STRINGS 65536

typedef struct cork_strtab_entry cork_strtab_entry;

struct cork_strtab_entry {
    uint32_t hash;
    uint32_t length;
    const char *str;
    uint32_t ref_count;
    cork_pool_marker marker;
    struct cork_strtab_entry *next;
};

typedef cork_status (*cork_strtab_foreach_fn)(const cork_strtab_entry *entry, void *userdata);

typedef struct cork_string_table {
    cork_strtab_entry *buckets[CORK_STRTAB_BUCKETS];
    cork_strtab_entry **entries;
    uint32_t entry_count;
    uint32_t entry_capacity;
    cork_pool *pool;
    uint32_t total_string_bytes;
    uint32_t total_strings;
    uint32_t hits;
    uint32_t misses;
} cork_string_table;

cork_status cork_string_table_init(cork_string_table *tab, cork_pool *pool);
void cork_string_table_destroy(cork_string_table *tab);
const char *cork_string_table_intern(cork_string_table *tab, const char *str, uint32_t len);
const char *cork_string_table_intern_cstr(cork_string_table *tab, const char *str);
cork_strtab_entry *cork_string_table_lookup(const cork_string_table *tab, const char *str, uint32_t len);
uint32_t cork_string_table_hash(const char *data, uint32_t len);
void cork_string_table_stats(const cork_string_table *tab, uint32_t *total, uint32_t *unique, uint32_t *hits, uint32_t *misses);
cork_status cork_string_table_remove(cork_string_table *tab, const char *str, uint32_t len);
void cork_string_table_clear(cork_string_table *tab);
bool cork_string_table_contains(const cork_string_table *tab, const char *str, uint32_t len);
uint32_t cork_string_table_memory_usage(const cork_string_table *tab);
cork_status cork_string_table_foreach(const cork_string_table *tab, cork_strtab_foreach_fn cb, void *userdata);
cork_status cork_string_table_merge(cork_string_table *tab, const cork_string_table *other);
cork_status cork_string_table_save(const cork_string_table *tab, cork_buffer *buf);
cork_status cork_string_table_load(cork_string_table *tab, cork_reader *rd);
void cork_string_table_compact(cork_string_table *tab);
const char *cork_string_table_find_prefix(const cork_string_table *tab, const char *str, uint32_t len);

#ifdef __cplusplus
}
#endif

#endif



/* end of string_table.h */
