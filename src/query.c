#include "cork/query.h"
#include "cork/compat.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

cork_status cork_query_init(cork_query *q, cork_pool *pool) {
    memset(q, 0, sizeof(*q));
    q->pool = pool;
    q->root = NULL;
    q->expr_count = 0;
    q->error_msg = NULL;
    return CORK_OK;
}

void cork_query_destroy(cork_query *q) {
    if (!q) return;
    free(q->error_msg);
    q->root = NULL;
    q->expr_count = 0;
}

cork_query_expr *cork_query_create_expr(cork_query *q, cork_query_op op) {
    cork_query_expr *expr;
    if (q->pool) {
        expr = (cork_query_expr *)cork_pool_alloc_zero(q->pool, sizeof(cork_query_expr));
    } else {
        expr = (cork_query_expr *)calloc(1, sizeof(cork_query_expr));
    }
    if (!expr) return NULL;
    expr->op = op;
    q->expr_count++;
    return expr;
}

cork_query_expr *cork_query_create_binary(cork_query *q, cork_query_op op, cork_query_expr *left, cork_query_expr *right) {
    cork_query_expr *expr = cork_query_create_expr(q, op);
    if (!expr) return NULL;
    expr->left = left;
    expr->right = right;
    return expr;
}

cork_query_expr *cork_query_create_unary(cork_query *q, cork_query_op op, cork_query_expr *operand) {
    cork_query_expr *expr = cork_query_create_expr(q, op);
    if (!expr) return NULL;
    expr->left = operand;
    return expr;
}

static cork_query_expr *cork_query_parse_expr(cork_query *q, const char **pos, const char *end) {
    const char *p = *pos;
    while (p < end && *p == ' ') p++;

    if (p >= end) return NULL;

    if (*p == '(') {
        p++;
        cork_query_expr *left = cork_query_parse_expr(q, &p, end);
        if (!left) return NULL;

        while (p < end && *p == ' ') p++;

        cork_query_op op = CORK_OP_TRUE;
        if (p + 2 <= end && memcmp(p, "&&", 2) == 0) { op = CORK_OP_AND; p += 2; }
        else if (p + 2 <= end && memcmp(p, "||", 2) == 0) { op = CORK_OP_OR; p += 2; }
        else if (p + 1 <= end && *p == '=') { op = CORK_OP_EQ; p++; }

        while (p < end && *p == ' ') p++;

        if (op == CORK_OP_TRUE) {
            *pos = p;
            return left;
        }

        cork_query_expr *right = cork_query_parse_expr(q, &p, end);
        if (!right) return NULL;

        while (p < end && *p == ' ') p++;
        if (p < end && *p == ')') p++;

        cork_query_expr *result = cork_query_create_binary(q, op, left, right);
        *pos = p;
        return result;
    }

    if (*p == '!') {
        p++;
        cork_query_expr *operand = cork_query_parse_expr(q, &p, end);
        if (!operand) return NULL;
        cork_query_expr *result = cork_query_create_unary(q, CORK_OP_NOT, operand);
        *pos = p;
        return result;
    }

    if (*p == '"') {
        p++;
        const char *str_start = p;
        while (p < end && *p != '"') p++;
        uint32_t str_len = (uint32_t)(p - str_start);
        if (p < end) p++;

        cork_query_expr *expr = cork_query_create_expr(q, CORK_OP_EQ);
        if (expr) {
            expr->value.string_val.str = str_start;
            expr->value.string_val.len = str_len;
        }
        *pos = p;
        return expr;
    }

    if (*p >= '0' && *p <= '9') {
        uint64_t val = 0;
        while (p < end && *p >= '0' && *p <= '9') {
            val = val * 10 + (*p - '0');
            p++;
        }
        cork_query_expr *expr = cork_query_create_expr(q, CORK_OP_EQ);
        if (expr) expr->value.uint_val = val;
        *pos = p;
        return expr;
    }

    if (p + 4 <= end && memcmp(p, "true", 4) == 0) {
        cork_query_expr *expr = cork_query_create_expr(q, CORK_OP_TRUE);
        *pos = p + 4;
        return expr;
    }

    if (p + 5 <= end && memcmp(p, "false", 5) == 0) {
        cork_query_expr *expr = cork_query_create_expr(q, CORK_OP_FALSE);
        *pos = p + 5;
        return expr;
    }

    return NULL;
}

cork_status cork_query_parse(cork_query *q, const char *expression, uint32_t length) {
    if (!expression || length == 0) return CORK_ERR_INVALID;
    const char *end = expression + length;
    const char *pos = expression;
    q->root = cork_query_parse_expr(q, &pos, end);
    if (!q->root) return CORK_ERR_INVALID;
    return CORK_OK;
}

static bool eval_compare(uint64_t a, uint64_t b, cork_query_op op) {
    switch (op) {
        case CORK_OP_EQ: return a == b;
        case CORK_OP_NEQ: return a != b;
        case CORK_OP_GT: return a > b;
        case CORK_OP_GTE: return a >= b;
        case CORK_OP_LT: return a < b;
        case CORK_OP_LTE: return a <= b;
        default: return false;
    }
}

bool cork_query_eval_node(const cork_query_expr *expr, const cork_ast_node *node) {
    if (!expr) return true;

    switch (expr->op) {
        case CORK_OP_TRUE:
            return true;
        case CORK_OP_FALSE:
            return false;
        case CORK_OP_NOT:
            return !cork_query_eval_node(expr->left, node);
        case CORK_OP_AND:
            return cork_query_eval_node(expr->left, node) && cork_query_eval_node(expr->right, node);
        case CORK_OP_OR:
            return cork_query_eval_node(expr->left, node) || cork_query_eval_node(expr->right, node);
        case CORK_OP_EQ:
        case CORK_OP_NEQ:
        case CORK_OP_GT:
        case CORK_OP_GTE:
        case CORK_OP_LT:
        case CORK_OP_LTE: {
            if (expr->field_number > 0 && node && node->field_number == expr->field_number) {
                return eval_compare(node->value.uint_val, expr->value.uint_val, expr->op);
            }
            return false;
        }
        case CORK_OP_EXISTS:
            return node != NULL;
        case CORK_OP_HAS_FIELD:
            if (!node) return false;
            for (uint32_t i = 0; i < node->child_count; i++) {
                if (node->children[i]->field_number == expr->field_number) return true;
            }
            return false;
        default:
            return false;
    }
}

cork_status cork_query_execute(const cork_query *q, const cork_ast *ast, cork_query_result *result) {
    if (!q->root || !ast) return CORK_ERR_INVALID;

    result->pool = q->pool;
    result->count = 0;
    result->nodes = NULL;

    for (uint32_t i = 0; i < ast->root->child_count; i++) {
        if (cork_query_eval_node(q->root, ast->root->children[i])) {
            if (result->count >= result->capacity) {
                uint32_t new_cap = result->capacity ? result->capacity * 2 : 16;
                cork_ast_node **new_nodes = (cork_ast_node **)realloc(result->nodes, new_cap * sizeof(cork_ast_node *));
                if (!new_nodes) return CORK_ERR_NOMEM;
                result->nodes = new_nodes;
                result->capacity = new_cap;
            }
            result->nodes[result->count] = ast->root->children[i];
            result->count++;
        }
    }
    return CORK_OK;
}

void cork_query_result_free(cork_query_result *result) {
    free(result->nodes);
    result->nodes = NULL;
    result->count = 0;
    result->capacity = 0;
}

uint32_t cork_query_result_count(const cork_query_result *result) {
    return result ? result->count : 0;
}

const cork_ast_node *cork_query_result_get(const cork_query_result *result, uint32_t index) {
    if (index >= result->count) return NULL;
    return result->nodes[index];
}

void cork_query_print(const cork_query *q, void (*print_fn)(const char *)) {
    if (!q || !print_fn) return;
    print_fn("Query: ");
    if (q->root) {
        char buf[64];
        cork_snprintf(buf, sizeof(buf), "%u exprs", q->expr_count);
        print_fn(buf);
    }
    print_fn("\n");
}

cork_status cork_query_compile(cork_query *q, const char *expression) {
    return cork_query_parse(q, expression, expression ? (uint32_t)strlen(expression) : 0);
}

bool cork_query_is_empty(const cork_query *q) {
    return !q || !q->root;
}

cork_status cork_query_bind_field(cork_query *q, uint32_t field_number) {
    if (!q->root) return CORK_ERR_INVALID;
    q->root->field_number = field_number;
    return CORK_OK;
}

void cork_query_result_init(cork_query_result *result) {
    memset(result, 0, sizeof(*result));
}

cork_status cork_query_result_add(cork_query_result *result, const cork_ast_node *node) {
    if (result->count >= result->capacity) {
        uint32_t new_cap = result->capacity ? result->capacity * 2 : 16;
        cork_ast_node **new_nodes = (cork_ast_node **)realloc(result->nodes, new_cap * sizeof(cork_ast_node *));
        if (!new_nodes) return CORK_ERR_NOMEM;
        result->nodes = new_nodes;
        result->capacity = new_cap;
    }
    result->nodes[result->count] = (cork_ast_node *)node;
    result->count++;
    return CORK_OK;
}



/* end of query.c */
