#ifndef CORK_PATH_H
#define CORK_PATH_H

#include "cork/types.h"
#include "cork/ast.h"
#include "cork/pool.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CORK_PATH_MAX_SEGMENTS 64
#define CORK_PATH_MAX_DEPTH    32

typedef enum {
    CORK_PATH_FIELD   = 0,
    CORK_PATH_INDEX   = 1,
    CORK_PATH_WILDCARD = 2,
    CORK_PATH_DESCENDANT = 3,
    CORK_PATH_KEY     = 4
} cork_path_segment_type;

typedef struct cork_path_segment {
    cork_path_segment_type type;
    union {
        uint32_t field_number;
        uint32_t array_index;
        struct {
            const char *key;
            uint32_t key_len;
        } key;
    } selector;
    struct cork_path_segment *next;
} cork_path_segment;

typedef struct cork_path {
    cork_path_segment *head;
    cork_path_segment *tail;
    uint32_t segment_count;
    cork_pool *pool;
    char *error_msg;
} cork_path;

typedef struct cork_path_match {
    cork_ast_node *node;
    uint32_t depth;
    struct cork_path_match *next;
} cork_path_match;

typedef struct cork_path_result {
    cork_path_match *matches;
    uint32_t match_count;
    cork_pool *pool;
} cork_path_result;

cork_status cork_path_init(cork_path *path, cork_pool *pool);
void cork_path_destroy(cork_path *path);
cork_status cork_path_parse(cork_path *path, const char *expression, uint32_t length);
cork_path_segment *cork_path_add_segment(cork_path *path, cork_path_segment_type type);
cork_status cork_path_resolve(const cork_path *path, const cork_ast_node *root, cork_path_result *result);
bool cork_path_match_node(const cork_path_segment *seg, const cork_ast_node *node);
cork_status cork_path_serialize(const cork_path *path, cork_buffer *buf);
cork_status cork_path_deserialize(cork_path *path, cork_reader *rd);
uint32_t cork_path_segment_count(const cork_path *path);
const cork_path_segment *cork_path_get_segment(const cork_path *path, uint32_t index);
cork_status cork_path_to_string(const cork_path *path, char *buf, uint32_t len);

#ifdef __cplusplus
}
#endif

#endif



/* end of path.h */


