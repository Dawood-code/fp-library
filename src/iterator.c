#include "cork/iterator.h"
#include <string.h>
#include <stdlib.h>

cork_status cork_message_iter_init(cork_message_iterator *it, const cork_message *msg, cork_iter_order order) {
    memset(it, 0, sizeof(*it));
    it->message = msg;
    it->order = order;
    it->filter = CORK_ITER_FIELD_TYPE_ANY;
    it->field_number_filter = 0;
    it->current_index = 0;
    it->count = msg ? msg->field_count : 0;
    memset(&it->state, 0, sizeof(it->state));
    it->state.started = false;
    return CORK_OK;
}

cork_status cork_message_iter_set_filter(cork_message_iterator *it, cork_iter_field_filter filter) {
    it->filter = filter;
    return CORK_OK;
}

cork_status cork_message_iter_set_field(cork_message_iterator *it, uint32_t field_number) {
    it->field_number_filter = field_number;
    return CORK_OK;
}

static bool cork_message_iter_matches(const cork_message_iterator *it, const cork_field_value *fv) {
    if (it->field_number_filter > 0 && fv->field_number != it->field_number_filter) {
        return false;
    }

    switch (it->filter) {
        case CORK_ITER_FIELD_TYPE_ANY:
            return true;
        case CORK_ITER_FIELD_TYPE_INT:
            return fv->field_type == CORK_FIELD_INT32 || fv->field_type == CORK_FIELD_INT64 ||
                   fv->field_type == CORK_FIELD_UINT32 || fv->field_type == CORK_FIELD_UINT64 ||
                   fv->field_type == CORK_FIELD_ENUM;
        case CORK_ITER_FIELD_TYPE_STRING:
            return fv->field_type == CORK_FIELD_STRING;
        case CORK_ITER_FIELD_TYPE_BYTES:
            return fv->field_type == CORK_FIELD_BYTES;
        case CORK_ITER_FIELD_TYPE_MSG:
            return fv->field_type == CORK_FIELD_MESSAGE;
        case CORK_ITER_FIELD_TYPE_RES:
            return fv->field_type == CORK_FIELD_RESOURCE;
        case CORK_ITER_FIELD_TYPE_FLOAT:
            return fv->field_type == CORK_FIELD_FLOAT || fv->field_type == CORK_FIELD_DOUBLE;
        case CORK_ITER_FIELD_TYPE_BOOL:
            return fv->field_type == CORK_FIELD_BOOL;
        default:
            return true;
    }
}

bool cork_message_iter_next(cork_message_iterator *it) {
    if (!it->message) return false;

    if (!it->state.started) {
        it->state.started = true;
        if (it->order == CORK_ITER_BACKWARD) {
            it->current_index = it->count;
        } else {
            it->current_index = 0;
        }
    }

    while (true) {
        if (it->order == CORK_ITER_BACKWARD) {
            if (it->current_index == 0) {
                it->state.finished = true;
                return false;
            }
            it->current_index--;
        } else {
            if (it->current_index >= it->count) {
                it->state.finished = true;
                return false;
            }
            it->current_index++;
        }

        uint32_t idx = it->order == CORK_ITER_BACKWARD ? it->current_index : it->current_index - 1;
        if (idx < it->count) {
            const cork_field_value *fv = &it->message->fields[idx];
            if (cork_message_iter_matches(it, fv)) {
                it->current = (cork_field_value *)fv;
                it->current_index = it->order == CORK_ITER_BACKWARD ? it->current_index : idx + 1;
                return true;
            }
        }

        if ((it->order == CORK_ITER_FORWARD && it->current_index >= it->count) ||
            (it->order == CORK_ITER_BACKWARD && it->current_index == 0)) {
            it->state.finished = true;
            return false;
        }
    }
}

const cork_field_value *cork_message_iter_get(const cork_message_iterator *it) {
    return it->current;
}

void cork_message_iter_skip(cork_message_iterator *it, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        if (!cork_message_iter_next(it)) break;
    }
}

void cork_message_iter_reset(cork_message_iterator *it) {
    it->current_index = 0;
    it->current = NULL;
    memset(&it->state, 0, sizeof(it->state));
}

static bool cork_ast_iter_next_preorder(cork_ast_iterator *it) {
    if (!it->state.started) {
        it->state.started = true;
        it->state.stack[0] = 0;
        it->state.stack_depth = 1;
        it->current = it->root;
        it->depth = 0;
        return true;
    }

    if (it->state.stack_depth == 0) return false;

    const cork_ast_node *current = it->current;
    uint32_t idx = it->state.stack[it->state.stack_depth - 1];

    if (current && idx < current->child_count) {
        const cork_ast_node *child = current->children[idx];
        it->state.stack[it->state.stack_depth - 1]++;
        it->state.stack[it->state.stack_depth] = 0;
        it->state.stack_depth++;
        it->current = child;
        it->depth = child->depth;
        return true;
    }

    it->state.stack_depth--;
    if (it->state.stack_depth > 0) {
        it->current = it->root;
        it->depth = 0;
        uint32_t d = 0;
        for (uint32_t i = 1; i < it->state.stack_depth; i++) {
            if (d < it->state.stack[i]) {
                if (it->current->child_count > it->state.stack[i]) {
                    it->current = it->current->children[it->state.stack[i]];
                    d++;
                }
            }
        }
        return cork_ast_iter_next_preorder(it);
    }

    return false;
}

cork_status cork_ast_iter_init(cork_ast_iterator *it, const cork_ast_node *root, cork_iter_order order) {
    memset(it, 0, sizeof(*it));
    it->root = root;
    it->order = order;
    it->filter = CORK_ITER_FIELD_TYPE_ANY;
    it->current = NULL;
    it->depth = 0;
    memset(&it->state, 0, sizeof(it->state));
    return CORK_OK;
}

bool cork_ast_iter_next(cork_ast_iterator *it) {
    if (!it->root) return false;

    if (it->order == CORK_ITER_PREORDER) {
        return cork_ast_iter_next_preorder(it);
    }

    if (!it->state.started) {
        it->state.started = true;
        it->state.current_index = 0;
        it->current = it->root;
        return true;
    }

    it->state.current_index++;
    if (it->state.current_index < it->root->child_count) {
        it->current = it->root->children[it->state.current_index];
        return true;
    }
    return false;
}

const cork_ast_node *cork_ast_iter_get(const cork_ast_iterator *it) {
    return it->current;
}

uint32_t cork_ast_iter_depth(const cork_ast_iterator *it) {
    return it->depth;
}

void cork_ast_iter_set_order(cork_ast_iterator *it, cork_iter_order order) {
    it->order = order;
}

cork_iter_order cork_ast_iter_get_order(const cork_ast_iterator *it) {
    return it->order;
}

cork_status cork_ast_iter_skip_subtree(cork_ast_iterator *it) {
    (void)it;
    return CORK_OK;
}

cork_status cork_ast_iter_init_preorder(cork_ast_iterator *it, const cork_ast_node *root) {
    cork_ast_iter_init(it, root, CORK_ITER_PREORDER);
    return CORK_OK;
}

cork_status cork_ast_iter_init_postorder(cork_ast_iterator *it, const cork_ast_node *root) {
    cork_ast_iter_init(it, root, CORK_ITER_POSTORDER);
    uint32_t count = 0;
    const cork_ast_node *node = root;
    while (node) {
        while (node->child_count > 0) node = node->children[0];
        it->state.stack[count++] = (uint32_t)(uintptr_t)node;
        if (count >= CORK_ITERATOR_MAX_DEPTH) break;
        if (node->parent && node->parent->child_count > 1) {
            for (uint32_t i = 0; i < node->parent->child_count; i++) {
                if (node->parent->children[i] == node && i + 1 < node->parent->child_count) {
                    node = node->parent->children[i + 1];
                    goto next_sibling_found;
                }
            }
        }
        node = node->parent;
        next_sibling_found:;
    }
    it->state.stack_depth = count;
    it->state.started = true;
    return CORK_OK;
}

void cork_ast_iter_push_state(cork_ast_iterator *it) {
    if (it->state.stack_depth < CORK_ITERATOR_MAX_DEPTH) {
        it->state.stack[it->state.stack_depth] = it->state.current_index;
        it->state.stack_depth++;
    }
}

void cork_ast_iter_pop_state(cork_ast_iterator *it) {
    if (it->state.stack_depth > 0) {
        it->state.stack_depth--;
        it->state.current_index = it->state.stack[it->state.stack_depth];
    }
}

bool cork_ast_iter_has_next(const cork_ast_iterator *it) {
    return it->current != NULL;
}

uint32_t cork_ast_iter_child_count(const cork_ast_iterator *it) {
    return it->current ? it->current->child_count : 0;
}

const cork_ast_node *cork_ast_iter_parent(const cork_ast_iterator *it) {
    return it->current ? it->current->parent : NULL;
}

cork_status cork_ast_iter_next_sibling(cork_ast_iterator *it) {
    if (!it->current || !it->current->parent) return CORK_ERR_NOT_FOUND;
    const cork_ast_node *parent = it->current->parent;
    for (uint32_t i = 0; i < parent->child_count; i++) {
        if (parent->children[i] == it->current && i + 1 < parent->child_count) {
            it->current = parent->children[i + 1];
            return CORK_OK;
        }
    }
    return CORK_ERR_NOT_FOUND;
}



/* end of iterator.c */
