#ifndef CORK_AST_H
#define CORK_AST_H

#include "cork/types.h"
#include "cork/message.h"
#include "cork/pool.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    CORK_AST_ROOT           = 0,
    CORK_AST_MESSAGE        = 1,
    CORK_AST_FIELD          = 2,
    CORK_AST_ARRAY          = 3,
    CORK_AST_MAP            = 4,
    CORK_AST_STRING         = 5,
    CORK_AST_BYTES          = 6,
    CORK_AST_INT            = 7,
    CORK_AST_UINT           = 8,
    CORK_AST_FLOAT          = 9,
    CORK_AST_BOOL           = 10,
    CORK_AST_NULL           = 11,
    CORK_AST_RESOURCE_REF   = 12
} cork_ast_node_type;

typedef struct cork_ast_node {
    cork_ast_node_type type;
    uint32_t field_number;
    uint32_t field_type;
    uint32_t depth;
    uint32_t child_count;
    uint32_t child_capacity;
    struct cork_ast_node **children;
    struct cork_ast_node *parent;
    union {
        uint64_t uint_val;
        int64_t int_val;
        double float_val;
        bool bool_val;
        struct {
            const char *data;
            uint32_t length;
        } string_val;
        struct {
            const uint8_t *data;
            uint32_t length;
        } bytes_val;
        struct {
            cork_resource_id res_id;
            cork_session_id sess_id;
        } resource_val;
    } value;
} cork_ast_node;

typedef struct cork_ast {
    cork_ast_node *root;
    cork_pool *pool;
    uint32_t node_count;
    uint32_t depth;
} cork_ast;

cork_status cork_ast_init(cork_ast *ast, cork_pool *pool);
void cork_ast_destroy(cork_ast *ast);
cork_ast_node *cork_ast_create_node(cork_ast *ast, cork_ast_node_type type);
cork_status cork_ast_add_child(cork_ast *ast, cork_ast_node *parent, cork_ast_node *child);
cork_ast_node *cork_ast_from_message(const cork_message *msg, cork_pool *pool);
cork_status cork_ast_to_message(const cork_ast_node *node, cork_message *msg);
cork_ast_node *cork_ast_find_field(const cork_ast_node *root, uint32_t field_number);
cork_ast_node *cork_ast_find_path(const cork_ast_node *root, const char *path);
cork_status cork_ast_serialize(const cork_ast *ast, cork_buffer *buf);
cork_status cork_ast_deserialize(cork_ast *ast, cork_reader *rd);
void cork_ast_print(const cork_ast *ast, void (*print_fn)(const char *));
void cork_ast_print_node(const cork_ast_node *node, void (*print_fn)(const char *), uint32_t indent);
uint32_t cork_ast_node_count(const cork_ast *ast);
uint32_t cork_ast_depth(const cork_ast *ast);
cork_ast_node *cork_ast_root(const cork_ast *ast);
bool cork_ast_is_empty(const cork_ast *ast);

#ifdef __cplusplus
}
#endif

#endif



/* end of ast.h */


