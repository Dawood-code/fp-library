#ifndef CORK_ITERATOR_H
#define CORK_ITERATOR_H

#include "cork/types.h"
#include "cork/message.h"
#include "cork/ast.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CORK_ITERATOR_MAX_DEPTH 64

typedef enum {
    CORK_ITER_FORWARD  = 0,
    CORK_ITER_BACKWARD = 1,
    CORK_ITER_PREORDER = 2,
    CORK_ITER_POSTORDER = 3,
    CORK_ITER_LEAVES   = 4
} cork_iter_order;

typedef enum {
    CORK_ITER_FIELD_TYPE_ANY    = 0,
    CORK_ITER_FIELD_TYPE_INT    = 1,
    CORK_ITER_FIELD_TYPE_STRING = 2,
    CORK_ITER_FIELD_TYPE_BYTES  = 3,
    CORK_ITER_FIELD_TYPE_MSG    = 4,
    CORK_ITER_FIELD_TYPE_RES    = 5,
    CORK_ITER_FIELD_TYPE_FLOAT  = 6,
    CORK_ITER_FIELD_TYPE_BOOL   = 7
} cork_iter_field_filter;

typedef struct cork_iterator_state {
    uint32_t current_index;
    uint32_t depth;
    uint32_t stack[CORK_ITERATOR_MAX_DEPTH];
    uint32_t stack_depth;
    bool started;
    bool finished;
} cork_iterator_state;

typedef struct cork_message_iterator {
    const cork_message *message;
    cork_iter_order order;
    cork_iter_field_filter filter;
    uint32_t field_number_filter;
    cork_iterator_state state;
    cork_field_value *current;
    uint32_t current_index;
    uint32_t count;
} cork_message_iterator;

typedef struct cork_ast_iterator {
    const cork_ast_node *root;
    cork_iter_order order;
    cork_iter_field_filter filter;
    cork_iterator_state state;
    const cork_ast_node *current;
    uint32_t depth;
} cork_ast_iterator;

cork_status cork_message_iter_init(cork_message_iterator *it, const cork_message *msg, cork_iter_order order);
cork_status cork_message_iter_set_filter(cork_message_iterator *it, cork_iter_field_filter filter);
cork_status cork_message_iter_set_field(cork_message_iterator *it, uint32_t field_number);
bool cork_message_iter_next(cork_message_iterator *it);
const cork_field_value *cork_message_iter_get(const cork_message_iterator *it);
void cork_message_iter_skip(cork_message_iterator *it, uint32_t count);
void cork_message_iter_reset(cork_message_iterator *it);

cork_status cork_ast_iter_init(cork_ast_iterator *it, const cork_ast_node *root, cork_iter_order order);
bool cork_ast_iter_next(cork_ast_iterator *it);
const cork_ast_node *cork_ast_iter_get(const cork_ast_iterator *it);
uint32_t cork_ast_iter_depth(const cork_ast_iterator *it);
void cork_ast_iter_set_order(cork_ast_iterator *it, cork_iter_order order);
cork_iter_order cork_ast_iter_get_order(const cork_ast_iterator *it);
cork_status cork_ast_iter_skip_subtree(cork_ast_iterator *it);
cork_status cork_ast_iter_init_preorder(cork_ast_iterator *it, const cork_ast_node *root);
cork_status cork_ast_iter_init_postorder(cork_ast_iterator *it, const cork_ast_node *root);
void cork_ast_iter_push_state(cork_ast_iterator *it);
void cork_ast_iter_pop_state(cork_ast_iterator *it);
bool cork_ast_iter_has_next(const cork_ast_iterator *it);
uint32_t cork_ast_iter_child_count(const cork_ast_iterator *it);
const cork_ast_node *cork_ast_iter_parent(const cork_ast_iterator *it);
cork_status cork_ast_iter_next_sibling(cork_ast_iterator *it);

#ifdef __cplusplus
}
#endif

#endif



/* end of iterator.h */


