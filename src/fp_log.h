#ifndef FP_LOG_H
#define FP_LOG_H

#include "fp_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FP_LOG_LEVEL_NONE   0
#define FP_LOG_LEVEL_ERROR  1
#define FP_LOG_LEVEL_WARN   2
#define FP_LOG_LEVEL_INFO   3
#define FP_LOG_LEVEL_DEBUG  4
#define FP_LOG_LEVEL_TRACE  5

void fp_log_init(int level);
void fp_log_shutdown(void);
void fp_log_set_level(int level);
int fp_log_get_level(void);

void fp_log_vwrite(int level, const char* format, va_list args);
void fp_log_write_fmt(int level, const char* format, ...);
void fp_log_hexdump(int level, const char* label, const uint8_t* data, uint32_t length);

const char* fp_log_level_string(int level);

void fp_log_write_indent(int level, int indent, const char* format, ...);
void fp_log_write_hex(int level, const char* label, const uint8_t* data, uint32_t length);
int fp_log_parse_level(const char* level_str);
void fp_log_flush(void);
bool fp_log_is_enabled(int level);

#ifdef __cplusplus
}
#endif

#endif
