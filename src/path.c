#include "cork/path.h"
#include "cork/encoder.h"
#include "cork/compat.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

cork_status cork_path_init(cork_path *path, cork_pool *pool) {
    memset(path, 0, sizeof(*path));
    path->pool = pool;
    return CORK_OK;
}

void cork_path_destroy(cork_path *path) {
    if (!path) return;
    cork_path_segment *seg = path->head;
    while (seg) {
        cork_path_segment *next = seg->next;
        free(seg);
        seg = next;
    }
    path->head = NULL;
    path->tail = NULL;
    path->segment_count = 0;
    free(path->error_msg);
    path->error_msg = NULL;
}

cork_path_segment *cork_path_add_segment(cork_path *path, cork_path_segment_type type) {
    cork_path_segment *seg = (cork_path_segment *)calloc(1, sizeof(cork_path_segment));
    if (!seg) return NULL;
    seg->type = type;

    if (path->tail) {
        path->tail->next = seg;
    } else {
        path->head = seg;
    }
    path->tail = seg;
    path->segment_count++;
    return seg;
}

cork_status cork_path_parse(cork_path *path, const char *expression, uint32_t length) {
    if (!expression || length == 0) return CORK_ERR_INVALID;

    const char *p = expression;
    const char *end = expression + length;

    if (*p == '/') p++;

    while (p < end) {
        if (*p == '*') {
            cork_path_segment *seg = cork_path_add_segment(path, CORK_PATH_WILDCARD);
            if (!seg) return CORK_ERR_NOMEM;
            seg->selector.field_number = 0;
            p++;
        } else if (*p == '.') {
            p++;
            continue;
        } else if (*p == '[') {
            p++;
            uint32_t index = 0;
            while (p < end && *p >= '0' && *p <= '9') {
                index = index * 10 + (*p - '0');
                p++;
            }
            cork_path_segment *seg = cork_path_add_segment(path, CORK_PATH_INDEX);
            if (!seg) return CORK_ERR_NOMEM;
            seg->selector.array_index = index;
            if (p < end && *p == ']') p++;
        } else if (*p >= '0' && *p <= '9') {
            uint32_t field_num = 0;
            while (p < end && *p >= '0' && *p <= '9') {
                field_num = field_num * 10 + (*p - '0');
                p++;
            }
            cork_path_segment *seg = cork_path_add_segment(path, CORK_PATH_FIELD);
            if (!seg) return CORK_ERR_NOMEM;
            seg->selector.field_number = field_num;
        } else {
            const char *key_start = p;
            while (p < end && *p != '/' && *p != '.' && *p != '[' && *p != ']') p++;
            uint32_t key_len = (uint32_t)(p - key_start);

            cork_path_segment *seg = cork_path_add_segment(path, CORK_PATH_KEY);
            if (!seg) return CORK_ERR_NOMEM;
            if (path->pool) {
                seg->selector.key.key = cork_pool_strndup(path->pool, key_start, key_len);
                seg->selector.key.key_len = key_len;
            } else {
                seg->selector.key.key = key_start;
                seg->selector.key.key_len = key_len;
            }
        }
        if (p < end && *p == '/') p++;
    }

    return path->segment_count > 0 ? CORK_OK : CORK_ERR_INVALID;
}

bool cork_path_match_node(const cork_path_segment *seg, const cork_ast_node *node) {
    if (!seg || !node) return false;

    switch (seg->type) {
        case CORK_PATH_FIELD:
            return node->field_number == seg->selector.field_number;
        case CORK_PATH_WILDCARD:
            return true;
        case CORK_PATH_INDEX: {
            if (!node->parent) return false;
            uint32_t idx = 0;
            for (uint32_t i = 0; i < node->parent->child_count; i++) {
                if (node->parent->children[i] == node) {
                    return idx == seg->selector.array_index;
                }
                if (node->parent->children[i]->field_number == node->field_number) {
                    idx++;
                }
            }
            return false;
        }
        case CORK_PATH_KEY:
            return false;
        default:
            return false;
    }
}

static void cork_path_resolve_recursive(const cork_path_segment *seg, const cork_ast_node *node, cork_path_result *result) {
    if (!seg || !node) return;

    if (cork_path_match_node(seg, node)) {
        if (seg->next) {
            cork_path_segment *next = seg->next;
            if (next->type == CORK_PATH_DESCENDANT) {
                for (uint32_t i = 0; i < node->child_count; i++) {
                    cork_path_resolve_recursive(next->next ? next->next : next, node->children[i], result);
                }
            } else {
                for (uint32_t i = 0; i < node->child_count; i++) {
                    cork_path_resolve_recursive(next, node->children[i], result);
                }
            }
        } else {
            result->match_count++;
            if (result->match_count == 1) {
                result->matches = (cork_path_match *)calloc(1, sizeof(cork_path_match));
            } else {
                cork_path_match *new_matches = (cork_path_match *)realloc(result->matches, result->match_count * sizeof(cork_path_match));
                if (!new_matches) return;
                result->matches = new_matches;
            }
            cork_path_match *match = &result->matches[result->match_count - 1];
            match->node = (cork_ast_node *)node;
            match->depth = node->depth;
            return;
        }
    }

    if (!seg->next) {
        for (uint32_t i = 0; i < node->child_count; i++) {
            cork_path_resolve_recursive(seg, node->children[i], result);
        }
    }
}

cork_status cork_path_resolve(const cork_path *path, const cork_ast_node *root, cork_path_result *result) {
    if (!path->head || !root) return CORK_ERR_INVALID;

    memset(result, 0, sizeof(*result));
    result->pool = path->pool;

    cork_path_resolve_recursive(path->head, root, result);

    return result->match_count > 0 ? CORK_OK : CORK_ERR_NOT_FOUND;
}

cork_status cork_path_serialize(const cork_path *path, cork_buffer *buf) {
    cork_buffer_write_uint32(buf, path->segment_count);
    cork_path_segment *seg = path->head;
    while (seg) {
        cork_buffer_write_varint(buf, seg->type);
        cork_buffer_write_varint(buf, seg->selector.field_number);
        seg = seg->next;
    }
    return CORK_OK;
}

cork_status cork_path_deserialize(cork_path *path, cork_reader *rd) {
    uint64_t count;
    cork_status status = cork_reader_read_varint(rd, &count);
    if (status != CORK_OK) return status;
    for (uint64_t i = 0; i < count; i++) {
        uint64_t type, fn;
        cork_reader_read_varint(rd, &type);
        cork_reader_read_varint(rd, &fn);
        cork_path_segment *seg = cork_path_add_segment(path, (cork_path_segment_type)type);
        if (seg) seg->selector.field_number = (uint32_t)fn;
    }
    return CORK_OK;
}

uint32_t cork_path_segment_count(const cork_path *path) {
    return path ? path->segment_count : 0;
}

const cork_path_segment *cork_path_get_segment(const cork_path *path, uint32_t index) {
    cork_path_segment *seg = path->head;
    for (uint32_t i = 0; seg && i < index; i++) seg = seg->next;
    return seg;
}

cork_status cork_path_to_string(const cork_path *path, char *buf, uint32_t len) {
    if (!path || !buf || len == 0) return CORK_ERR_INVALID;
    uint32_t pos = 0;
    cork_path_segment *seg = path->head;
    while (seg && pos < len) {
        if (pos > 0 && pos < len - 1) buf[pos++] = '/';
        switch (seg->type) {
            case CORK_PATH_FIELD:
                pos += cork_snprintf(buf + pos, len - pos, "%u", seg->selector.field_number);
                break;
            case CORK_PATH_WILDCARD:
                if (pos < len - 1) buf[pos++] = '*';
                break;
            case CORK_PATH_INDEX:
                pos += cork_snprintf(buf + pos, len - pos, "[%u]", seg->selector.array_index);
                break;
            case CORK_PATH_KEY:
                if (seg->selector.key.key && pos < len)
                    pos += cork_snprintf(buf + pos, len - pos, "%.*s", seg->selector.key.key_len, seg->selector.key.key);
                break;
            default:
                break;
        }
        seg = seg->next;
    }
    if (pos < len) buf[pos] = '\0';
    return CORK_OK;
}

bool cork_path_is_empty(const cork_path *path) {
    return !path || path->segment_count == 0;
}

cork_status cork_path_clear(cork_path *path) {
    cork_path_destroy(path);
    return cork_path_init(path, path->pool);
}

cork_status cork_path_remove_last(cork_path *path) {
    if (!path->head) return CORK_ERR_NOT_FOUND;
    if (path->head == path->tail) {
        free(path->head);
        path->head = path->tail = NULL;
    } else {
        cork_path_segment *seg = path->head;
        while (seg->next != path->tail) seg = seg->next;
        free(path->tail);
        seg->next = NULL;
        path->tail = seg;
    }
    path->segment_count--;
    return CORK_OK;
}



/* end of path.c */
