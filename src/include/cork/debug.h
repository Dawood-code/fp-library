#ifndef CORK_DEBUG_H
#define CORK_DEBUG_H

#include "cork/types.h"
#include "cork/message.h"
#include "cork/ast.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CORK_DEBUG_MAX_TRACE 1024
#define CORK_DEBUG_MAX_BACKTRACE 64

typedef enum {
    CORK_LOG_NONE   = 0,
    CORK_LOG_ERROR  = 1,
    CORK_LOG_WARN   = 2,
    CORK_LOG_INFO   = 3,
    CORK_LOG_DEBUG  = 4,
    CORK_LOG_TRACE  = 5
} cork_log_level;

typedef struct cork_trace_entry {
    const char *function;
    const char *file;
    uint32_t line;
    uint32_t timestamp;
    cork_log_level level;
    char message[256];
} cork_trace_entry;

typedef struct cork_debug_context {
    cork_log_level level;
    cork_trace_entry trace[CORK_DEBUG_MAX_TRACE];
    uint32_t trace_count;
    uint32_t trace_capacity;
    uint32_t warnings;
    uint32_t errors;
    uint32_t indent_level;
    bool enabled;
    bool trace_enabled;
    void (*log_fn)(cork_log_level level, const char *msg);
} cork_debug_context;

cork_status cork_debug_init(cork_debug_context *ctx);
void cork_debug_set_level(cork_debug_context *ctx, cork_log_level lvl);
void cork_debug_log(cork_debug_context *ctx, cork_log_level lvl, const char *file, uint32_t line, const char *func, const char *fmt, ...);
void cork_debug_trace(cork_debug_context *ctx, const char *file, uint32_t line, const char *func);
void cork_debug_dump_trace(const cork_debug_context *ctx);
void cork_debug_dump_message(cork_debug_context *ctx, const cork_message *msg);
void cork_debug_dump_ast(cork_debug_context *ctx, const cork_ast *ast);
void cork_debug_dump_hex(cork_debug_context *ctx, const void *data, uint32_t len);
const cork_trace_entry *cork_debug_get_trace(const cork_debug_context *ctx, uint32_t *count);
uint32_t cork_debug_error_count(const cork_debug_context *ctx);
uint32_t cork_debug_warning_count(const cork_debug_context *ctx);
cork_log_level cork_debug_get_level(const cork_debug_context *ctx);
void cork_debug_clear_trace(cork_debug_context *ctx);
cork_status cork_debug_log_message(cork_debug_context *ctx, const cork_message *msg);
cork_status cork_debug_log_hex(cork_debug_context *ctx, cork_log_level lvl, const char *label, const void *data, uint32_t len);
void cork_debug_enable_trace(cork_debug_context *ctx);
void cork_debug_disable_trace(cork_debug_context *ctx);
bool cork_debug_trace_enabled(const cork_debug_context *ctx);
void cork_debug_set_error_count(cork_debug_context *ctx, uint32_t errors);
void cork_debug_set_warning_count(cork_debug_context *ctx, uint32_t warnings);
void cork_debug_inc_errors(cork_debug_context *ctx);
void cork_debug_inc_warnings(cork_debug_context *ctx);
const char *cork_debug_level_name(cork_log_level lvl);
void cork_debug_indent(cork_debug_context *ctx);
void cork_debug_unindent(cork_debug_context *ctx);

#define CORK_LOG_ERROR(ctx, fmt, ...) cork_debug_log(ctx, CORK_LOG_ERROR, __FILE__, __LINE__, __func__, fmt, ##__VA_ARGS__)
#define CORK_LOG_WARN(ctx, fmt, ...) cork_debug_log(ctx, CORK_LOG_WARN, __FILE__, __LINE__, __func__, fmt, ##__VA_ARGS__)
#define CORK_LOG_INFO(ctx, fmt, ...) cork_debug_log(ctx, CORK_LOG_INFO, __FILE__, __LINE__, __func__, fmt, ##__VA_ARGS__)
#define CORK_LOG_DEBUG(ctx, fmt, ...) cork_debug_log(ctx, CORK_LOG_DEBUG, __FILE__, __LINE__, __func__, fmt, ##__VA_ARGS__)
#define CORK_LOG_TRACE(ctx, fmt, ...) cork_debug_log(ctx, CORK_LOG_TRACE, __FILE__, __LINE__, __func__, fmt, ##__VA_ARGS__)

#ifdef __cplusplus
}
#endif

#endif

cork_status cork_debug_set_log_fn(cork_debug_context *ctx, void (*log_fn)(cork_log_level, const char *));
void cork_debug_set_enabled(cork_debug_context *ctx, bool enabled);
bool cork_debug_is_enabled(const cork_debug_context *ctx);
uint32_t cork_debug_log_count(const cork_debug_context *ctx);



/* end of debug.h */


