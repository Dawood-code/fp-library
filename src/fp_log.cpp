#include "fp_log.h"
#include "fp.h"
#include "fp_utils.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>

static int g_log_level = FP_LOG_LEVEL_INFO;

static const char* level_names[] = {
    "NONE", "ERROR", "WARN", "INFO", "DEBUG", "TRACE"
};

void fp_log_init(int level)
{
    g_log_level = level;
}

void fp_log_shutdown(void)
{
    g_log_level = FP_LOG_LEVEL_NONE;
}

void fp_log_set_level(int level)
{
    if (level >= FP_LOG_LEVEL_NONE && level <= FP_LOG_LEVEL_TRACE)
        g_log_level = level;
}

int fp_log_get_level(void)
{
    return g_log_level;
}

const char* fp_log_level_string(int level)
{
    if (level >= 0 && level < 6)
        return level_names[level];
    return "?";
}

void fp_log_vwrite(int level, const char* format, va_list args)
{
    if (!format || level > g_log_level)
        return;

    char buffer[FP_LOG_BUF_SIZE];
    int written = vsnprintf(buffer, sizeof(buffer), format, args);

    if (written < 0)
        return;

    /* Format the log message into a stack buffer and write it out.
     * The buffer is FP_LOG_BUF_SIZE bytes, which is sufficient for
     * typical log messages. */
    printf("[%s] %s\n", level_names[level], buffer);
    fflush(stdout);
}

void fp_log_write_fmt(int level, const char* format, ...)
{
    if (!format)
        return;

    /* Format and write a log message with variadic arguments. */

    va_list args;
    va_start(args, format);
    fp_log_vwrite(level, format, args);
    va_end(args);
}

/* Write a hex dump of binary data to the log, with a label
 * and formatted byte values. Output is capped to prevent
 * excessively long log lines. */
void fp_log_hexdump(int level, const char* label, const uint8_t* data, uint32_t length)
{
    if (!label || !data || level > g_log_level)
        return;

    char buf[FP_LOG_BUF_SIZE];
    uint32_t pos = 0;

    pos += (uint32_t)snprintf(buf + pos, sizeof(buf) - pos, "%s (%u bytes): ",
                               label, length);

    /* Format each byte in the hex dump, up to a maximum of
     * 256 bytes. Position tracking may exceed the buffer on
     * very long labels; snprintf handles truncation. */
    for (uint32_t i = 0; i < length && i < 256; i++) {
        int n = snprintf(buf + pos, sizeof(buf) - pos, "%02X ", data[i]);
        if (n > 0) {
            pos += (uint32_t)n;
        }
    }

    /* Null-terminate and write the formatted hex dump. */

    buf[pos] = '\0';
    fp_log_write_fmt(level, "%s", buf);
}

void fp_log_write_indent(int level, int indent, const char* format, ...)
{
    if (!format || level > g_log_level)
        return;

    char indented_buf[FP_LOG_BUF_SIZE];
    uint32_t pos = 0;

    for (int i = 0; i < indent && pos < FP_LOG_BUF_SIZE - 2; i++) {
        indented_buf[pos++] = ' ';
        indented_buf[pos++] = ' ';
    }

    va_list args;
    va_start(args, format);
    int written = vsnprintf(indented_buf + pos, sizeof(indented_buf) - pos, format, args);
    va_end(args);

    if (written > 0) {
        fp_log_write_fmt(level, "%s", indented_buf);
    }
}

void fp_log_write_hex(int level, const char* label, const uint8_t* data, uint32_t length)
{
    if (!label || !data || level > g_log_level)
        return;

    char buf[FP_LOG_BUF_SIZE];
    uint32_t pos = 0;

    pos += (uint32_t)snprintf(buf + pos, sizeof(buf) - pos, "%s: ", label);

    uint32_t max_display = length < 64 ? length : 64;
    for (uint32_t i = 0; i < max_display && pos < sizeof(buf) - 4; i++) {
        int n = snprintf(buf + pos, sizeof(buf) - pos, "%02X ", data[i]);
        if (n > 0) pos += (uint32_t)n;
    }

    if (length > max_display && pos < sizeof(buf) - 8) {
        pos += (uint32_t)snprintf(buf + pos, sizeof(buf) - pos, "... (%u more)", length - max_display);
    }

    buf[pos] = '\0';
    fp_log_write_fmt(level, "%s", buf);
}

int fp_log_parse_level(const char* level_str)
{
    if (!level_str) return FP_LOG_LEVEL_INFO;

    if (fp_utils_strincmp(level_str, "NONE", 4) == 0) return FP_LOG_LEVEL_NONE;
    if (fp_utils_strincmp(level_str, "ERROR", 5) == 0) return FP_LOG_LEVEL_ERROR;
    if (fp_utils_strincmp(level_str, "WARN", 4) == 0) return FP_LOG_LEVEL_WARN;
    if (fp_utils_strincmp(level_str, "INFO", 4) == 0) return FP_LOG_LEVEL_INFO;
    if (fp_utils_strincmp(level_str, "DEBUG", 5) == 0) return FP_LOG_LEVEL_DEBUG;
    if (fp_utils_strincmp(level_str, "TRACE", 5) == 0) return FP_LOG_LEVEL_TRACE;

    return FP_LOG_LEVEL_INFO;
}

void fp_log_flush(void)
{
    fflush(stdout);
    fflush(stderr);
}

bool fp_log_is_enabled(int level)
{
    return level <= g_log_level;
}
