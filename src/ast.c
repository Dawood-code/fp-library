#include "cork/ast.h"
#include "cork/compat.h"
#include "cork/decoder.h"
#include "cork/encoder.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

cork_status cork_ast_init(cork_ast *ast, cork_pool *pool) {
    memset(ast, 0, sizeof(*ast));
    ast->pool = pool;
    ast->root = NULL;

    if (pool) {
        ast->root = (cork_ast_node *)cork_pool_alloc_zero(pool, sizeof(cork_ast_node));
    } else {
        ast->root = (cork_ast_node *)calloc(1, sizeof(cork_ast_node));
    }
    if (!ast->root) return CORK_ERR_NOMEM;
    ast->root->type = CORK_AST_ROOT;
    ast->root->depth = 0;
    ast->node_count = 1;
    return CORK_OK;
}

static void cork_ast_free_node(cork_ast_node *node) {
    if (!node) return;
    if (node->children) {
        for (uint32_t i = 0; i < node->child_count; i++) {
            cork_ast_free_node(node->children[i]);
        }
        free(node->children);
    }
    if (node->type == CORK_AST_ROOT) {
        free(node);
    }
}

void cork_ast_destroy(cork_ast *ast) {
    if (!ast) return;
    if (ast->pool) {
        cork_pool_reset(ast->pool);
    } else {
        cork_ast_free_node(ast->root);
    }
    ast->root = NULL;
    ast->node_count = 0;
    ast->depth = 0;
}

cork_ast_node *cork_ast_create_node(cork_ast *ast, cork_ast_node_type type) {
    cork_ast_node *node;
    if (ast->pool) {
        node = (cork_ast_node *)cork_pool_alloc_zero(ast->pool, sizeof(cork_ast_node));
    } else {
        node = (cork_ast_node *)calloc(1, sizeof(cork_ast_node));
    }
    if (!node) return NULL;
    node->type = type;
    node->depth = 0;
    node->parent = NULL;
    node->children = NULL;
    node->child_count = 0;
    node->child_capacity = 0;
    ast->node_count++;
    return node;
}

cork_status cork_ast_add_child(cork_ast *ast, cork_ast_node *parent, cork_ast_node *child) {
    if (!parent || !child) return CORK_ERR_INVALID;

    if (parent->child_count >= parent->child_capacity) {
        uint32_t new_cap = parent->child_capacity ? parent->child_capacity * 2 : 4;
        cork_ast_node **new_children = (cork_ast_node **)realloc(parent->children, new_cap * sizeof(cork_ast_node *));
        if (!new_children) return CORK_ERR_NOMEM;
        parent->children = new_children;
        parent->child_capacity = new_cap;
    }

    child->parent = parent;
    child->depth = parent->depth + 1;
    parent->children[parent->child_count] = child;
    parent->child_count++;

    if (child->depth > ast->depth) ast->depth = child->depth;
    return CORK_OK;
}

static cork_status cork_field_to_ast(const cork_field_value *fv, cork_ast *ast, cork_ast_node *parent) {
    cork_ast_node_type node_type;
    switch (fv->field_type) {
        case CORK_FIELD_INT32:
        case CORK_FIELD_INT64:
        case CORK_FIELD_ENUM:
            node_type = CORK_AST_INT; break;
        case CORK_FIELD_UINT32:
        case CORK_FIELD_UINT64:
            node_type = CORK_AST_UINT; break;
        case CORK_FIELD_FLOAT:
            node_type = CORK_AST_FLOAT; break;
        case CORK_FIELD_DOUBLE:
            node_type = CORK_AST_FLOAT; break;
        case CORK_FIELD_BOOL:
            node_type = CORK_AST_BOOL; break;
        case CORK_FIELD_STRING:
            node_type = CORK_AST_STRING; break;
        case CORK_FIELD_BYTES:
            node_type = CORK_AST_BYTES; break;
        case CORK_FIELD_RESOURCE:
            node_type = CORK_AST_RESOURCE_REF; break;
        case CORK_FIELD_MESSAGE:
            node_type = CORK_AST_MESSAGE; break;
        default:
            return CORK_OK;
    }

    cork_ast_node *node = cork_ast_create_node(ast, node_type);
    if (!node) return CORK_ERR_NOMEM;
    node->field_number = fv->field_number;
    node->field_type = fv->field_type;

    switch (node_type) {
        case CORK_AST_INT:
            node->value.int_val = (int64_t)fv->value.varint_val;
            break;
        case CORK_AST_UINT:
            node->value.uint_val = fv->value.varint_val;
            break;
        case CORK_AST_FLOAT:
            if (fv->wire_type == CORK_WIRE_FIXED32) {
                float f;
                memcpy(&f, &fv->value.fixed32_val, 4);
                node->value.float_val = (double)f;
            } else {
                memcpy(&node->value.float_val, &fv->value.fixed64_val, 8);
            }
            break;
        case CORK_AST_BOOL:
            node->value.bool_val = (fv->value.varint_val != 0);
            break;
        case CORK_AST_STRING:
        case CORK_AST_BYTES:
            node->value.string_val.data = (const char *)fv->value.bytes.data;
            node->value.string_val.length = fv->value.bytes.data_len;
            break;
        case CORK_AST_RESOURCE_REF:
            if (fv->value.res.resource) {
                node->value.resource_val.res_id = fv->value.res.resource->res_id;
                node->value.resource_val.sess_id = fv->value.res.resource->sess_id;
            }
            break;
        default:
            break;
    }

    return cork_ast_add_child(ast, parent, node);
}

cork_ast_node *cork_ast_from_message(const cork_message *msg, cork_pool *pool) {
    cork_ast *ast = (cork_ast *)calloc(1, sizeof(cork_ast));
    if (!ast) return NULL;

    cork_status status = cork_ast_init(ast, pool);
    if (status != CORK_OK) {
        free(ast);
        return NULL;
    }

    for (uint32_t i = 0; i < msg->field_count; i++) {
        status = cork_field_to_ast(&msg->fields[i], ast, ast->root);
        if (status != CORK_OK) {
            cork_ast_destroy(ast);
            free(ast);
            return NULL;
        }
    }

    cork_ast_node *root = ast->root;
    free(ast);
    return root;
}

cork_ast_node *cork_ast_find_field(const cork_ast_node *root, uint32_t field_number) {
    if (!root) return NULL;
    for (uint32_t i = 0; i < root->child_count; i++) {
        if (root->children[i]->field_number == field_number) {
            return root->children[i];
        }
    }
    return NULL;
}

cork_ast_node *cork_ast_find_path(const cork_ast_node *root, const char *path) {
    if (!root || !path) return NULL;

    const cork_ast_node *current = root;
    const char *p = path;

    while (*p) {
        while (*p == '/' || *p == '.') p++;
        if (!*p) break;

        if (*p >= '0' && *p <= '9') {
            uint32_t field_num = 0;
            while (*p >= '0' && *p <= '9') {
                field_num = field_num * 10 + (*p - '0');
                p++;
            }
            const cork_ast_node *found = NULL;
            for (uint32_t i = 0; i < current->child_count; i++) {
                if (current->children[i]->field_number == field_num) {
                    found = current->children[i];
                    break;
                }
            }
            if (!found) return NULL;
            current = found;
        } else if (*p == '*') {
            p++;
            if (current->child_count > 0)
                current = current->children[0];
            else
                return NULL;
        } else {
            return NULL;
        }
    }

    return (cork_ast_node *)current;
}

void cork_ast_print(const cork_ast *ast, void (*print_fn)(const char *)) {
    if (!ast || !print_fn) return;
    print_fn("AST Root\n");
    for (uint32_t i = 0; i < ast->root->child_count; i++) {
        cork_ast_node *child = ast->root->children[i];
        char buf[256];
        cork_snprintf(buf, sizeof(buf), "  Field %u (type=%u)", child->field_number, child->field_type);
        print_fn(buf);
        print_fn("\n");
    }
}

cork_status cork_ast_to_message(const cork_ast_node *root, cork_message *msg) {
    if (!root || !msg) return CORK_ERR_INVALID;
    for (uint32_t i = 0; i < root->child_count; i++) {
        cork_ast_node *child = root->children[i];
        cork_field_value *fv = cork_message_add_field(msg);
        if (!fv) return CORK_ERR_NOMEM;
        fv->field_number = child->field_number;
        fv->field_type = child->field_type;
        fv->wire_type = CORK_WIRE_VARINT;
        fv->value.varint_val = child->value.uint_val;
        fv->length = 0;
    }
    return CORK_OK;
}

cork_status cork_ast_serialize(const cork_ast *ast, cork_buffer *buf) {
    if (!ast || !buf) return CORK_ERR_INVALID;
    cork_buffer_write_uint32(buf, ast->node_count);
    cork_buffer_write_uint32(buf, ast->depth);
    for (uint32_t i = 0; i < ast->root->child_count; i++) {
        cork_ast_node *child = ast->root->children[i];
        cork_buffer_write_varint(buf, child->field_number);
        cork_buffer_write_varint(buf, child->field_type);
        cork_buffer_write_varint(buf, child->value.uint_val);
        cork_buffer_write_varint(buf, child->child_count);
    }
    return CORK_OK;
}

cork_status cork_ast_deserialize(cork_ast *ast, cork_reader *rd) {
    if (!ast || !rd) return CORK_ERR_INVALID;
    uint64_t node_count, depth;
    cork_status status = cork_reader_read_varint(rd, &node_count);
    if (status != CORK_OK) return status;
    status = cork_reader_read_varint(rd, &depth);
    if (status != CORK_OK) return status;
    ast->node_count = (uint32_t)node_count;
    ast->depth = (uint32_t)depth;
    for (uint64_t i = 0; i < node_count && i < 1024; i++) {
        cork_ast_node *node = cork_ast_create_node(ast, CORK_AST_STRING);
        if (!node) return CORK_ERR_NOMEM;
        uint64_t fn, ft, val, cc;
        cork_reader_read_varint(rd, &fn);
        cork_reader_read_varint(rd, &ft);
        cork_reader_read_varint(rd, &val);
        cork_reader_read_varint(rd, &cc);
        node->field_number = (uint32_t)fn;
        node->field_type = (uint32_t)ft;
        node->value.uint_val = val;
        cork_ast_add_child(ast, ast->root, node);
    }
    return CORK_OK;
}

void cork_ast_print_node(const cork_ast_node *node, void (*print_fn)(const char *), uint32_t indent) {
    if (!node || !print_fn) return;
    char buf[512];
    char indent_str[128];
    uint32_t pos = 0;
    for (uint32_t i = 0; i < indent && pos < 127; i++) indent_str[pos++] = ' ';
    indent_str[pos] = '\0';
    cork_snprintf(buf, sizeof(buf), "%sNode type=%u field=%u", indent_str, node->type, node->field_number);
    print_fn(buf);
    print_fn("\n");
    for (uint32_t i = 0; i < node->child_count; i++) {
        cork_ast_print_node(node->children[i], print_fn, indent + 2);
    }
}

uint32_t cork_ast_node_count(const cork_ast *ast) {
    return ast ? ast->node_count : 0;
}

uint32_t cork_ast_depth(const cork_ast *ast) {
    return ast ? ast->depth : 0;
}

cork_ast_node *cork_ast_root(const cork_ast *ast) {
    return ast ? ast->root : NULL;
}

bool cork_ast_is_empty(const cork_ast *ast) {
    return !ast || !ast->root || ast->root->child_count == 0;
}



/* end of ast.c */


/* eof */
