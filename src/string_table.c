#include "cork/string_table.h"
#include <stdlib.h>
#include <string.h>

uint32_t cork_string_table_hash(const char *data, uint32_t len) {
    uint32_t hash = 5381;
    for (uint32_t i = 0; i < len; i++) {
        hash = ((hash << 5) + hash) + (uint8_t)data[i];
    }
    return hash;
}

cork_status cork_string_table_init(cork_string_table *tab, cork_pool *pool) {
    memset(tab, 0, sizeof(*tab));
    tab->pool = pool;
    tab->entry_capacity = 1024;
    tab->entries = (cork_strtab_entry **)calloc(tab->entry_capacity, sizeof(cork_strtab_entry *));
    if (!tab->entries) return CORK_ERR_NOMEM;
    return CORK_OK;
}

void cork_string_table_destroy(cork_string_table *tab) {
    for (uint32_t i = 0; i < CORK_STRTAB_BUCKETS; i++) {
        cork_strtab_entry *entry = tab->buckets[i];
        while (entry) {
            cork_strtab_entry *next = entry->next;
            free(entry);
            entry = next;
        }
        tab->buckets[i] = NULL;
    }
    free(tab->entries);
    tab->entries = NULL;
    tab->entry_count = 0;
    tab->total_strings = 0;
}

cork_strtab_entry *cork_string_table_lookup(const cork_string_table *tab, const char *str, uint32_t len) {
    uint32_t hash = cork_string_table_hash(str, len);
    uint32_t bucket = hash % CORK_STRTAB_BUCKETS;
    cork_strtab_entry *entry = tab->buckets[bucket];
    while (entry) {
        if (entry->hash == hash && entry->length == len &&
            memcmp(entry->str, str, len) == 0) {
            return entry;
        }
        entry = entry->next;
    }
    return NULL;
}

const char *cork_string_table_intern(cork_string_table *tab, const char *str, uint32_t len) {
    if (!str || len == 0) return NULL;

    cork_strtab_entry *existing = cork_string_table_lookup(tab, str, len);
    if (existing) {
        existing->ref_count++;
        tab->hits++;
        return existing->str;
    }

    tab->misses++;

    cork_strtab_entry *entry = (cork_strtab_entry *)calloc(1, sizeof(cork_strtab_entry));
    if (!entry) return NULL;

    char *str_copy;
    if (tab->pool) {
        str_copy = cork_pool_strndup(tab->pool, str, len);
    } else {
        str_copy = (char *)malloc(len + 1);
        if (str_copy) {
            memcpy(str_copy, str, len);
            str_copy[len] = '\0';
        }
    }
    if (!str_copy) {
        free(entry);
        return NULL;
    }

    entry->hash = cork_string_table_hash(str, len);
    entry->length = len;
    entry->str = str_copy;
    entry->ref_count = 1;

    uint32_t bucket = entry->hash % CORK_STRTAB_BUCKETS;
    entry->next = tab->buckets[bucket];
    tab->buckets[bucket] = entry;

    if (tab->entry_count >= tab->entry_capacity) {
        uint32_t new_cap = tab->entry_capacity * 2;
        cork_strtab_entry **new_entries = (cork_strtab_entry **)realloc(tab->entries, new_cap * sizeof(cork_strtab_entry *));
        if (new_entries) {
            tab->entries = new_entries;
            tab->entry_capacity = new_cap;
        }
    }
    if (tab->entry_count < tab->entry_capacity) {
        tab->entries[tab->entry_count] = entry;
        tab->entry_count++;
    }

    tab->total_string_bytes += len + 1;
    tab->total_strings++;

    return entry->str;
}

const char *cork_string_table_intern_cstr(cork_string_table *tab, const char *str) {
    if (!str) return NULL;
    return cork_string_table_intern(tab, str, (uint32_t)strlen(str));
}

void cork_string_table_stats(const cork_string_table *tab, uint32_t *total, uint32_t *unique, uint32_t *hits, uint32_t *misses) {
    if (total) *total = tab->total_strings;
    if (unique) *unique = tab->entry_count;
    if (hits) *hits = tab->hits;
    if (misses) *misses = tab->misses;
}

cork_status cork_string_table_remove(cork_string_table *tab, const char *str, uint32_t len) {
    uint32_t hash = cork_string_table_hash(str, len);
    uint32_t bucket = hash % CORK_STRTAB_BUCKETS;
    cork_strtab_entry **pp = &tab->buckets[bucket];
    while (*pp) {
        cork_strtab_entry *entry = *pp;
        if (entry->hash == hash && entry->length == len && memcmp(entry->str, str, len) == 0) {
            if (--entry->ref_count == 0) {
                *pp = entry->next;
                if (tab->pool) {
                    cork_pool_rewind(tab->pool, entry->marker);
                } else {
                    free((void*)entry->str);
                }
                for (uint32_t i = 0; i < tab->entry_count; i++) {
                    if (tab->entries[i] == entry) {
                        tab->entries[i] = tab->entries[tab->entry_count - 1];
                        break;
                    }
                }
                tab->entry_count--;
                tab->total_strings--;
                free(entry);
            }
            return CORK_OK;
        }
        pp = &entry->next;
    }
    return CORK_ERR_NOT_FOUND;
}

void cork_string_table_clear(cork_string_table *tab) {
    cork_string_table_destroy(tab);
    cork_string_table_init(tab, tab->pool);
}

bool cork_string_table_contains(const cork_string_table *tab, const char *str, uint32_t len) {
    return cork_string_table_lookup(tab, str, len) != NULL;
}

uint32_t cork_string_table_memory_usage(const cork_string_table *tab) {
    uint32_t total = sizeof(cork_string_table) + tab->entry_capacity * sizeof(cork_strtab_entry *);
    for (uint32_t i = 0; i < CORK_STRTAB_BUCKETS; i++) {
        cork_strtab_entry *entry = tab->buckets[i];
        while (entry) {
            total += sizeof(cork_strtab_entry) + entry->length + 1;
            entry = entry->next;
        }
    }
    return total;
}

cork_status cork_string_table_foreach(const cork_string_table *tab, cork_strtab_foreach_fn cb, void *userdata) {
    for (uint32_t i = 0; i < CORK_STRTAB_BUCKETS; i++) {
        cork_strtab_entry *entry = tab->buckets[i];
        while (entry) {
            cork_status status = cb(entry, userdata);
            if (status != CORK_OK) return status;
            entry = entry->next;
        }
    }
    return CORK_OK;
}

cork_status cork_string_table_merge(cork_string_table *tab, const cork_string_table *other) {
    for (uint32_t i = 0; i < CORK_STRTAB_BUCKETS; i++) {
        cork_strtab_entry *entry = other->buckets[i];
        while (entry) {
            cork_string_table_intern(tab, entry->str, entry->length);
            entry = entry->next;
        }
    }
    return CORK_OK;
}

cork_status cork_string_table_save(const cork_string_table *tab, cork_buffer *buf) {
    cork_status status = cork_buffer_write_uint32(buf, tab->entry_count);
    if (status != CORK_OK) return status;
    for (uint32_t i = 0; i < CORK_STRTAB_BUCKETS; i++) {
        cork_strtab_entry *entry = tab->buckets[i];
        while (entry) {
            cork_buffer_write_varint(buf, entry->length);
            cork_buffer_write_bytes(buf, entry->str, entry->length);
            cork_buffer_write_varint(buf, entry->ref_count);
            entry = entry->next;
        }
    }
    return CORK_OK;
}

cork_status cork_string_table_load(cork_string_table *tab, cork_reader *rd) {
    uint64_t count;
    cork_status status = cork_reader_read_varint(rd, &count);
    if (status != CORK_OK) return status;
    for (uint64_t i = 0; i < count; i++) {
        uint64_t len;
        status = cork_reader_read_varint(rd, &len);
        if (status != CORK_OK) return status;
        const char *str = (const char *)cork_reader_current_ptr(rd);
        cork_reader_skip(rd, (uint32_t)len);
        uint64_t rc;
        cork_reader_read_varint(rd, &rc);
        (void)rc;
        cork_string_table_intern(tab, str, (uint32_t)len);
    }
    return CORK_OK;
}

void cork_string_table_compact(cork_string_table *tab) {
    (void)tab;
}

const char *cork_string_table_find_prefix(const cork_string_table *tab, const char *str, uint32_t len) {
    for (uint32_t i = 0; i < CORK_STRTAB_BUCKETS; i++) {
        cork_strtab_entry *entry = tab->buckets[i];
        while (entry) {
            uint32_t min_len = entry->length < len ? entry->length : len;
            if (memcmp(entry->str, str, min_len) == 0) return entry->str;
            entry = entry->next;
        }
    }
    return NULL;
}



/* end of string_table.c */
