#ifndef CORK_QUERY_H
#define CORK_QUERY_H

#include "cork/types.h"
#include "cork/ast.h"
#include "cork/pool.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    CORK_OP_EQ           = 0,
    CORK_OP_NEQ          = 1,
    CORK_OP_GT           = 2,
    CORK_OP_GTE          = 3,
    CORK_OP_LT           = 4,
    CORK_OP_LTE          = 5,
    CORK_OP_AND          = 6,
    CORK_OP_OR           = 7,
    CORK_OP_NOT          = 8,
    CORK_OP_EXISTS       = 9,
    CORK_OP_MATCHES      = 10,
    CORK_OP_CONTAINS     = 11,
    CORK_OP_IN           = 12,
    CORK_OP_HAS_FIELD    = 13,
    CORK_OP_SIZE         = 14,
    CORK_OP_TRUE         = 15,
    CORK_OP_FALSE        = 16
} cork_query_op;

typedef struct cork_query_expr {
    cork_query_op op;
    uint32_t field_number;
    struct cork_query_expr *left;
    struct cork_query_expr *right;
    union {
        uint64_t uint_val;
        int64_t int_val;
        double float_val;
        bool bool_val;
        struct {
            const char *str;
            uint32_t len;
        } string_val;
    } value;
} cork_query_expr;

typedef struct cork_query_result {
    cork_ast_node **nodes;
    uint32_t count;
    uint32_t capacity;
    cork_pool *pool;
} cork_query_result;

typedef struct cork_query {
    cork_query_expr *root;
    cork_pool *pool;
    uint32_t expr_count;
    char *error_msg;
} cork_query;

cork_status cork_query_init(cork_query *q, cork_pool *pool);
void cork_query_destroy(cork_query *q);
cork_status cork_query_parse(cork_query *q, const char *expression, uint32_t length);
cork_status cork_query_execute(const cork_query *q, const cork_ast *ast, cork_query_result *result);
bool cork_query_eval_node(const cork_query_expr *expr, const cork_ast_node *node);
cork_query_expr *cork_query_create_expr(cork_query *q, cork_query_op op);
cork_query_expr *cork_query_create_binary(cork_query *q, cork_query_op op, cork_query_expr *left, cork_query_expr *right);
cork_query_expr *cork_query_create_unary(cork_query *q, cork_query_op op, cork_query_expr *operand);
void cork_query_result_free(cork_query_result *result);
uint32_t cork_query_result_count(const cork_query_result *result);
const cork_ast_node *cork_query_result_get(const cork_query_result *result, uint32_t index);
void cork_query_print(const cork_query *q, void (*print_fn)(const char *));
cork_status cork_query_compile(cork_query *q, const char *expression);
bool cork_query_is_empty(const cork_query *q);
cork_status cork_query_bind_field(cork_query *q, uint32_t field_number);

#ifdef __cplusplus
}
#endif

#endif



/* end of query.h */
