#include "cork/debug.h"
#include "cork/compat.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>
#include <time.h>

cork_status cork_debug_init(cork_debug_context *ctx) {
    memset(ctx, 0, sizeof(*ctx));
    ctx->level = CORK_LOG_WARN;
    ctx->trace_capacity = CORK_DEBUG_MAX_TRACE;
    ctx->enabled = true;
    ctx->trace_enabled = false;
    ctx->log_fn = NULL;
    return CORK_OK;
}

void cork_debug_set_level(cork_debug_context *ctx, cork_log_level level) {
    ctx->level = level;
}

static const char *cork_log_level_name(cork_log_level level) {
    switch (level) {
        case CORK_LOG_ERROR: return "ERROR";
        case CORK_LOG_WARN:  return "WARN";
        case CORK_LOG_INFO:  return "INFO";
        case CORK_LOG_DEBUG: return "DEBUG";
        case CORK_LOG_TRACE: return "TRACE";
        default: return "UNKNOWN";
    }
}

void cork_debug_log(cork_debug_context *ctx, cork_log_level level, const char *file, uint32_t line, const char *func, const char *fmt, ...) {
    if (!ctx->enabled || level > ctx->level) return;

    if (ctx->trace_count < ctx->trace_capacity) {
        cork_trace_entry *entry = &ctx->trace[ctx->trace_count];
        entry->function = func;
        entry->file = file;
        entry->line = line;
        entry->timestamp = (uint32_t)time(NULL);
        entry->level = level;

        va_list ap;
        va_start(ap, fmt);
        vsnprintf(entry->message, sizeof(entry->message), fmt, ap);
        va_end(ap);

        ctx->trace_count++;
    }

    if (ctx->log_fn) {
        char msg[512];
        va_list ap;
        va_start(ap, fmt);
        vsnprintf(msg, sizeof(msg), fmt, ap);
        va_end(ap);
        ctx->log_fn(level, msg);
    }

    if (level == CORK_LOG_ERROR) ctx->errors++;
    if (level == CORK_LOG_WARN) ctx->warnings++;
}

void cork_debug_trace(cork_debug_context *ctx, const char *file, uint32_t line, const char *func) {
    if (!ctx->trace_enabled) return;

    if (ctx->trace_count < ctx->trace_capacity) {
        cork_trace_entry *entry = &ctx->trace[ctx->trace_count];
        entry->function = func;
        entry->file = file;
        entry->line = line;
        entry->timestamp = (uint32_t)time(NULL);
        entry->level = CORK_LOG_TRACE;
        snprintf(entry->message, sizeof(entry->message), "Enter %s", func);
        ctx->trace_count++;
    }
}

void cork_debug_dump_trace(const cork_debug_context *ctx) {
    for (uint32_t i = 0; i < ctx->trace_count; i++) {
        const cork_trace_entry *entry = &ctx->trace[i];
        fprintf(stderr, "[%s] %s:%u %s - %s\n",
                cork_log_level_name(entry->level),
                entry->file ? entry->file : "?",
                entry->line,
                entry->function ? entry->function : "?",
                entry->message);
    }
}

void cork_debug_dump_message(cork_debug_context *ctx, const cork_message *msg) {
    if (!ctx->enabled || !msg) return;

    char buf[512];
    snprintf(buf, sizeof(buf), "Message with %u fields, ref_count=%u, session=%u",
             msg->field_count, msg->ref_count, msg->session_id);
    cork_debug_log(ctx, CORK_LOG_INFO, __FILE__, __LINE__, __func__, "%s", buf);

    for (uint32_t i = 0; i < msg->field_count && i < 10; i++) {
        cork_field_value *fv = &msg->fields[i];
        char fbuf[256];
        switch (fv->field_type) {
            case CORK_FIELD_STRING:
                snprintf(fbuf, sizeof(fbuf), "  Field %u: string(%u bytes)",
                         fv->field_number, fv->value.bytes.data_len);
                break;
            case CORK_FIELD_INT32:
            case CORK_FIELD_INT64:
                snprintf(fbuf, sizeof(fbuf), "  Field %u: int(%llu)",
                         fv->field_number, (unsigned long long)fv->value.varint_val);
                break;
            case CORK_FIELD_MESSAGE:
                snprintf(fbuf, sizeof(fbuf), "  Field %u: message(%u bytes)",
                         fv->field_number, fv->length);
                break;
            case CORK_FIELD_BOOL:
                snprintf(fbuf, sizeof(fbuf), "  Field %u: bool(%s)",
                         fv->field_number, fv->value.varint_val ? "true" : "false");
                break;
            default:
                snprintf(fbuf, sizeof(fbuf), "  Field %u: type=%u len=%u",
                         fv->field_number, fv->field_type, fv->length);
                break;
        }
        cork_debug_log(ctx, CORK_LOG_DEBUG, __FILE__, __LINE__, __func__, "%s", fbuf);
    }

    if (msg->field_count > 10) {
        snprintf(buf, sizeof(buf), "  ... and %u more fields", msg->field_count - 10);
        cork_debug_log(ctx, CORK_LOG_DEBUG, __FILE__, __LINE__, __func__, "%s", buf);
    }
}

void cork_debug_dump_ast(cork_debug_context *ctx, const cork_ast *ast) {
    if (!ctx->enabled || !ast) return;

    char buf[256];
    snprintf(buf, sizeof(buf), "AST: %u nodes, depth=%u", ast->node_count, ast->depth);
    cork_debug_log(ctx, CORK_LOG_INFO, __FILE__, __LINE__, __func__, "%s", buf);

    for (uint32_t i = 0; i < ast->root->child_count; i++) {
        cork_ast_node *child = ast->root->children[i];
        snprintf(buf, sizeof(buf), "  Root child %u: field=%u type=%u",
                 i, child->field_number, child->type);
        cork_debug_log(ctx, CORK_LOG_DEBUG, __FILE__, __LINE__, __func__, "%s", buf);
    }
}

void cork_debug_dump_hex(cork_debug_context *ctx, const void *data, uint32_t len) {
    if (!ctx->enabled || !data) return;

    const uint8_t *bytes = (const uint8_t *)data;
    char line[128];
    uint32_t pos = 0;

    while (pos < len) {
        uint32_t remaining = len - pos;
        uint32_t chunk = remaining > 16 ? 16 : remaining;
        uint32_t n = snprintf(line, sizeof(line), "%04x: ", pos);

        for (uint32_t i = 0; i < chunk; i++) {
            n += snprintf(line + n, sizeof(line) - n, "%02x ", bytes[pos + i]);
        }

        for (uint32_t i = chunk; i < 16; i++) {
            n += snprintf(line + n, sizeof(line) - n, "   ");
        }

        line[n++] = ' ';
        for (uint32_t i = 0; i < chunk; i++) {
            uint8_t c = bytes[pos + i];
            line[n++] = (c >= 0x20 && c < 0x7F) ? (char)c : '.';
        }
        line[n] = '\0';

        cork_debug_log(ctx, CORK_LOG_DEBUG, __FILE__, __LINE__, __func__, "%s", line);
        pos += chunk;
    }
}

const cork_trace_entry *cork_debug_get_trace(const cork_debug_context *ctx, uint32_t *count) {
    if (count) *count = ctx->trace_count;
    return ctx->trace;
}

uint32_t cork_debug_error_count(const cork_debug_context *ctx) {
    return ctx->errors;
}

uint32_t cork_debug_warning_count(const cork_debug_context *ctx) {
    return ctx->warnings;
}

cork_log_level cork_debug_get_level(const cork_debug_context *ctx) {
    return ctx->level;
}

void cork_debug_clear_trace(cork_debug_context *ctx) {
    ctx->trace_count = 0;
}

cork_status cork_debug_log_message(cork_debug_context *ctx, const cork_message *msg) {
    char buf[128];
    cork_snprintf(buf, sizeof(buf), "Message with %u fields", msg->field_count);
    cork_debug_log(ctx, CORK_LOG_INFO, __FILE__, __LINE__, __func__, "%s", buf);
    return CORK_OK;
}

cork_status cork_debug_log_hex(cork_debug_context *ctx, cork_log_level level, const char *label, const void *data, uint32_t len) {
    const uint8_t *bytes = (const uint8_t *)data;
    char line[256];
    uint32_t pos = 0;
    pos += cork_snprintf(line + pos, sizeof(line) - pos, "%s: ", label);
    for (uint32_t i = 0; i < len && pos < sizeof(line) - 4; i++) {
        pos += cork_snprintf(line + pos, sizeof(line) - pos, "%02x ", bytes[i]);
    }
    cork_debug_log(ctx, level, __FILE__, __LINE__, __func__, "%s", line);
    return CORK_OK;
}

void cork_debug_enable_trace(cork_debug_context *ctx) {
    ctx->trace_enabled = true;
}

void cork_debug_disable_trace(cork_debug_context *ctx) {
    ctx->trace_enabled = false;
}

bool cork_debug_trace_enabled(const cork_debug_context *ctx) {
    return ctx->trace_enabled;
}

void cork_debug_set_error_count(cork_debug_context *ctx, uint32_t errors) {
    ctx->errors = errors;
}

void cork_debug_set_warning_count(cork_debug_context *ctx, uint32_t warnings) {
    ctx->warnings = warnings;
}

void cork_debug_inc_errors(cork_debug_context *ctx) {
    ctx->errors++;
}

void cork_debug_inc_warnings(cork_debug_context *ctx) {
    ctx->warnings++;
}

const char *cork_debug_level_name(cork_log_level lvl) {
    switch (lvl) {
        case CORK_LOG_TRACE: return "TRACE";
        case CORK_LOG_DEBUG: return "DEBUG";
        case CORK_LOG_INFO: return "INFO";
        case CORK_LOG_WARN: return "WARN";
        case CORK_LOG_ERROR: return "ERROR";
        default: return "UNKNOWN";
    }
}

void cork_debug_indent(cork_debug_context *ctx) {
    ctx->indent_level++;
}

void cork_debug_unindent(cork_debug_context *ctx) {
    if (ctx->indent_level > 0) ctx->indent_level--;
}

cork_status cork_debug_set_log_fn(cork_debug_context *ctx, void (*log_fn)(cork_log_level, const char *)) {
    if (!ctx) return CORK_ERR_INVALID;
    ctx->log_fn = log_fn;
    return CORK_OK;
}

void cork_debug_set_enabled(cork_debug_context *ctx, bool enabled) {
    if (ctx) ctx->enabled = enabled;
}

bool cork_debug_is_enabled(const cork_debug_context *ctx) {
    return ctx ? ctx->enabled : false;
}

uint32_t cork_debug_log_count(const cork_debug_context *ctx) {
    return ctx ? ctx->trace_count : 0;
}



/* end of debug.c */
