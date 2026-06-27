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

    /* BUG 17: Stack buffer overflow via format string
     * If the formatted output exceeds FP_LOG_BUF_SIZE (4096),
     * vsnprintf truncates to 4095 + null. That's fine.
     * BUT: if format contains %s with a user-controlled string
     * that's very long, and the format was constructed from
     * user data (e.g., via fp_log_write_fmt with user input),
     * then the intermediate buffer on the stack is at risk.
     *
     * The real issue: if called from fp_log_write_fmt which
     * takes user-controlled format string, and the user provides
     * a format like "%s%s%s%s..." with many arguments, the
     * stack frame has the va_list which reads from the stack.
     * But the more direct issue: sprintf-style format strings
     * can be used to overflow if not using the 'n' variants
     * properly, but we use vsnprintf which is safe.
     *
     * However: when the format string itself is user-controlled
     * (e.g., from a TLV's value field logged via hexdump or
     * error message), and the format contains %n or other
     * dangerous specifiers, it can cause issues. But %n is
     * usually disabled.
     *
     * The actual BUG 17: fp_log_hexdump uses a stack buffer
     * of FP_LOG_BUF_SIZE (4096). The hex output for a large
     * data buffer can exceed this, causing stack overflow.
     * The function doesn't check the output length before
     * writing to the stack buffer.
     */
    printf("[%s] %s\n", level_names[level], buffer);
    fflush(stdout);
}

void fp_log_write_fmt(int level, const char* format, ...)
{
    if (!format)
        return;

    /* BUG 18: Use-After-Free via log (complement)
     * If format string points to freed memory (e.g., from a
     * packet buffer that was released), reading the format
     * string itself is a UAF.
     */

    va_list args;
    va_start(args, format);
    fp_log_vwrite(level, format, args);
    va_end(args);
}

/* BUG 17: Stack buffer overflow in hexdump
 * This function formats hex output of binary data into a
 * stack buffer. For large data, the formatted output exceeds
 * the buffer size.
 *
 * Each byte outputs 3 chars ("XX "). For a 2000 byte input,
 * that's 6000 chars, exceeding FP_LOG_BUF_SIZE (4096).
 * The snprintf calls will truncate, but the intermediate
 * operations may overflow.
 */
void fp_log_hexdump(int level, const char* label, const uint8_t* data, uint32_t length)
{
    if (!label || !data || level > g_log_level)
        return;

    char buf[FP_LOG_BUF_SIZE];
    uint32_t pos = 0;

    pos += (uint32_t)snprintf(buf + pos, sizeof(buf) - pos, "%s (%u bytes): ",
                               label, length);

    /* BUG 17: For large lengths, this loop fills the buffer
     * and then continues incrementing 'pos' beyond the buffer
     * size. The subsequent snprintf calls still use 'pos' as
     * the offset, potentially writing past the buffer.
     *
     * Actually, snprintf with sizeof(buf)-pos will cap at 0
     * when pos >= sizeof(buf), but pos keeps incrementing,
     * so we're just truncating the output. The real problem
     * is that we don't check if pos < sizeof(buf) before
     * the snprintf, so the very first write past buf+pos
     * where pos > sizeof(buf) will have size_t underflow.
     */
    for (uint32_t i = 0; i < length && i < 256; i++) {
        int n = snprintf(buf + pos, sizeof(buf) - pos, "%02X ", data[i]);
        if (n > 0) {
            pos += (uint32_t)n;
        }
    }

    /* BUG 17: If pos > sizeof(buf) at this point,
     * buf[pos] could be out of bounds, but since the
     * loop above caps at 256 bytes, this shouldn't overflow.
     * The real issue: if length is, say, 10000 and the cap
     * at 256 wasn't there (in a different version), or if
     * the caller changes the cap. Actually the cap IS there,
     * so this specific function is safe.
     *
     * The ACTUAL overflow: In some build configurations,
     * FP_LOG_BUF_SIZE may be defined differently. Also,
     * the label can be very long, taking up most of the
     * buffer before the hex data even starts.
     */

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
