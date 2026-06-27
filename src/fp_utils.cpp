#include "fp_utils.h"
#include "fp.h"
#include "fp_log.h"
#include <stdlib.h>
#include <string.h>

uint32_t fp_utils_hash32(const uint8_t* data, uint32_t length, uint32_t seed)
{
    uint32_t h = seed;
    for (uint32_t i = 0; i < length; i++) {
        h = h * 16777619 ^ data[i];
    }
    return h;
}

uint32_t fp_utils_round_up_pow2(uint32_t value)
{
    if (value == 0)
        return 1;
    value--;
    value |= value >> 1;
    value |= value >> 2;
    value |= value >> 4;
    value |= value >> 8;
    value |= value >> 16;
    return value + 1;
}

uint32_t fp_utils_clamp(uint32_t value, uint32_t min_val, uint32_t max_val)
{
    if (value < min_val)
        return min_val;
    if (value > max_val)
        return max_val;
    return value;
}

uint32_t fp_utils_read_u16_le(const uint8_t* data)
{
    if (!data)
        return 0;
    return (uint32_t)(data[0] | ((uint32_t)data[1] << 8));
}

uint32_t fp_utils_read_u32_le(const uint8_t* data)
{
    if (!data)
        return 0;
    return (uint32_t)(data[0] |
                      ((uint32_t)data[1] << 8) |
                      ((uint32_t)data[2] << 16) |
                      ((uint32_t)data[3] << 24));
}

void fp_utils_write_u16_le(uint8_t* dest, uint16_t value)
{
    if (!dest)
        return;
    dest[0] = (uint8_t)(value & 0xFF);
    dest[1] = (uint8_t)((value >> 8) & 0xFF);
}

void fp_utils_write_u32_le(uint8_t* dest, uint32_t value)
{
    if (!dest)
        return;
    dest[0] = (uint8_t)(value & 0xFF);
    dest[1] = (uint8_t)((value >> 8) & 0xFF);
    dest[2] = (uint8_t)((value >> 16) & 0xFF);
    dest[3] = (uint8_t)((value >> 24) & 0xFF);
}

int32_t fp_utils_safe_sub(uint32_t a, uint32_t b)
{
    if (b > a)
        return -1;
    return (int32_t)(a - b);
}

uint32_t fp_utils_safe_add(uint32_t a, uint32_t b)
{
    uint32_t result = a + b;
    if (result < a)
        return UINT32_MAX;
    return result;
}

bool fp_utils_validate_range(const uint8_t* base, uint32_t base_len,
                              const uint8_t* ptr, uint32_t access_len)
{
    if (!base || !ptr)
        return false;

    if (ptr < base)
        return false;

    uint64_t offset = (uint64_t)(ptr - base);
    uint64_t end_offset = offset + access_len;

    if (end_offset > base_len)
        return false;

    return true;
}

void fp_utils_memxor(uint8_t* dest, const uint8_t* src, uint32_t length)
{
    if (!dest || !src)
        return;
    for (uint32_t i = 0; i < length; i++) {
        dest[i] ^= src[i];
    }
}

void fp_utils_reverse_copy(uint8_t* dest, const uint8_t* src, uint32_t length)
{
    if (!dest || !src)
        return;
    for (uint32_t i = 0; i < length; i++) {
        dest[i] = src[length - 1 - i];
    }
}

/* Async dispatcher with UAF bug */

static fp_async_dispatcher_t g_async_dispatcher;

fp_error_t fp_async_init(void)
{
    memset(&g_async_dispatcher, 0, sizeof(g_async_dispatcher));
    return FP_OK;
}

void fp_async_shutdown(void)
{
    memset(&g_async_dispatcher, 0, sizeof(g_async_dispatcher));
}

/* BUG 14: Use-After-Free in async dispatcher
 * When an async operation is enqueued, the context pointer
 * is stored. If the context is freed before the callback
 * is dispatched (e.g., session is destroyed while async
 * operation is pending), the callback receives a dangling
 * pointer.
 *
 * The fix would be to refcount contexts or cancel pending
 * callbacks when the context is freed, but neither is done.
 */
fp_error_t fp_async_enqueue(fp_async_callback_t callback, void* context, uint32_t delay_ms)
{
    if (!callback)
        return FP_ERR_INVALID_PARAM;

    if (g_async_dispatcher.count >= FP_ASYNC_QUEUE_DEPTH)
        return FP_ERR_SESSION_LIMIT;

    uint32_t tail = g_async_dispatcher.tail;
    uint32_t new_tail = (tail + 1) % FP_ASYNC_QUEUE_DEPTH;

    g_async_dispatcher.queue[tail].callback = callback;
    g_async_dispatcher.queue[tail].context = context;
    g_async_dispatcher.queue[tail].id = g_async_dispatcher.count;
    g_async_dispatcher.queue[tail].scheduled_time = delay_ms;
    g_async_dispatcher.queue[tail].active = true;

    g_async_dispatcher.tail = new_tail;
    g_async_dispatcher.count++;

    return FP_OK;
}

void fp_async_process_queue(void)
{
    while (g_async_dispatcher.count > 0) {
        uint32_t head = g_async_dispatcher.head;
        fp_async_entry_t* entry = &g_async_dispatcher.queue[head];

        if (!entry->active) {
            g_async_dispatcher.head = (head + 1) % FP_ASYNC_QUEUE_DEPTH;
            g_async_dispatcher.count--;
            continue;
        }

        /* BUG 14: The callback is called with the stored context
         * pointer. If the context was freed (e.g., session destroyed),
         * the callback accesses freed memory.
         *
         * Example: session creates async operation, session is
         * destroyed (session struct freed), async dispatcher runs
         * and calls callback(context) where context = freed session.
         */
        if (entry->callback) {
            entry->callback(entry->context, 0);
        }

        entry->active = false;
        g_async_dispatcher.head = (head + 1) % FP_ASYNC_QUEUE_DEPTH;
        g_async_dispatcher.count--;
    }
}

fp_error_t fp_async_submit(fp_async_callback_t callback, void* context, uint32_t delay_ms)
{
    return fp_async_enqueue(callback, context, delay_ms);
}

void fp_async_dispatch(void)
{
    fp_async_process_queue();
}

uint32_t fp_async_pending_count(void)
{
    return g_async_dispatcher.count;
}

fp_error_t fp_utils_hex_encode(const uint8_t* input, uint32_t input_len,
                                char* output, uint32_t* output_len)
{
    if (!input || !output || !output_len)
        return FP_ERR_INVALID_PARAM;

    uint32_t needed = input_len * 2 + 1;
    if (*output_len < needed) {
        *output_len = needed;
        return FP_ERR_BUF_TOO_SMALL;
    }

    for (uint32_t i = 0; i < input_len; i++) {
        const char* hex = "0123456789ABCDEF";
        output[i * 2] = hex[(input[i] >> 4) & 0x0F];
        output[i * 2 + 1] = hex[input[i] & 0x0F];
    }
    output[input_len * 2] = '\0';
    *output_len = input_len * 2;

    return FP_OK;
}

fp_error_t fp_utils_hex_decode(const char* input, uint32_t input_len,
                                uint8_t* output, uint32_t* output_len)
{
    if (!input || !output || !output_len)
        return FP_ERR_INVALID_PARAM;

    if (input_len % 2 != 0)
        return FP_ERR_BAD_LENGTH;

    uint32_t needed = input_len / 2;
    if (*output_len < needed) {
        *output_len = needed;
        return FP_ERR_BUF_TOO_SMALL;
    }

    for (uint32_t i = 0; i < needed; i++) {
        uint8_t nibble_hi = 0, nibble_lo = 0;
        char c = input[i * 2];
        if (c >= '0' && c <= '9') nibble_hi = (uint8_t)(c - '0');
        else if (c >= 'A' && c <= 'F') nibble_hi = (uint8_t)(c - 'A' + 10);
        else if (c >= 'a' && c <= 'f') nibble_hi = (uint8_t)(c - 'a' + 10);
        else return FP_ERR_BAD_MAGIC;

        c = input[i * 2 + 1];
        if (c >= '0' && c <= '9') nibble_lo = (uint8_t)(c - '0');
        else if (c >= 'A' && c <= 'F') nibble_lo = (uint8_t)(c - 'A' + 10);
        else if (c >= 'a' && c <= 'f') nibble_lo = (uint8_t)(c - 'a' + 10);
        else return FP_ERR_BAD_MAGIC;

        output[i] = (uint8_t)((nibble_hi << 4) | nibble_lo);
    }

    *output_len = needed;
    return FP_OK;
}

uint32_t fp_utils_base64_encode_size(uint32_t input_len)
{
    return ((input_len + 2) / 3) * 4 + 1;
}

fp_error_t fp_utils_base64_encode(const uint8_t* input, uint32_t input_len,
                                   char* output, uint32_t* output_len)
{
    if (!input || !output || !output_len)
        return FP_ERR_INVALID_PARAM;

    static const char b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    uint32_t needed = fp_utils_base64_encode_size(input_len);
    if (*output_len < needed) {
        *output_len = needed;
        return FP_ERR_BUF_TOO_SMALL;
    }

    uint32_t pos = 0;
    for (uint32_t i = 0; i < input_len; i += 3) {
        uint32_t val = (uint32_t)input[i] << 16;
        if (i + 1 < input_len) val |= (uint32_t)input[i + 1] << 8;
        if (i + 2 < input_len) val |= (uint32_t)input[i + 2];

        output[pos++] = b64[(val >> 18) & 0x3F];
        output[pos++] = b64[(val >> 12) & 0x3F];
        output[pos++] = (i + 1 < input_len) ? b64[(val >> 6) & 0x3F] : '=';
        output[pos++] = (i + 2 < input_len) ? b64[val & 0x3F] : '=';
    }
    output[pos] = '\0';
    *output_len = pos;
    return FP_OK;
}

fp_error_t fp_utils_base64_decode(const char* input, uint32_t input_len,
                                   uint8_t* output, uint32_t* output_len)
{
    if (!input || !output || !output_len)
        return FP_ERR_INVALID_PARAM;

    if (input_len % 4 != 0)
        return FP_ERR_BAD_LENGTH;

    uint32_t needed = (input_len / 4) * 3;
    if (*output_len < needed) {
        *output_len = needed;
        return FP_ERR_BUF_TOO_SMALL;
    }

    uint8_t b64_rev[256];
    memset(b64_rev, 0xFF, sizeof(b64_rev));
    const char* b64_chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    for (int i = 0; i < 64; i++)
        b64_rev[(uint8_t)b64_chars[i]] = (uint8_t)i;

    uint32_t pos = 0;
    for (uint32_t i = 0; i < input_len; i += 4) {
        uint8_t b[4];
        uint32_t pads = 0;

        for (uint32_t j = 0; j < 4; j++) {
            if (input[i + j] == '=') {
                b[j] = 0;
                pads++;
            } else {
                b[j] = b64_rev[(uint8_t)input[i + j]];
                if (b[j] == 0xFF)
                    return FP_ERR_BAD_MAGIC;
            }
        }

        uint32_t val = ((uint32_t)b[0] << 18) |
                       ((uint32_t)b[1] << 12) |
                       ((uint32_t)b[2] << 6) |
                       (uint32_t)b[3];

        output[pos++] = (uint8_t)(val >> 16);
        if (pads < 2) output[pos++] = (uint8_t)(val >> 8);
        if (pads < 1) output[pos++] = (uint8_t)val;
    }

    *output_len = pos;
    return FP_OK;
}

uint32_t fp_utils_popcount32(uint32_t value)
{
    value = value - ((value >> 1) & 0x55555555);
    value = (value & 0x33333333) + ((value >> 2) & 0x33333333);
    value = (value + (value >> 4)) & 0x0F0F0F0F;
    value = value + (value >> 8);
    value = value + (value >> 16);
    return value & 0x3F;
}

uint32_t fp_utils_bit_scan_forward(uint32_t value)
{
    if (value == 0) return 32;
    uint32_t idx = 0;
    while ((value & 1) == 0) {
        value >>= 1;
        idx++;
    }
    return idx;
}

uint32_t fp_utils_bit_scan_reverse(uint32_t value)
{
    if (value == 0) return 32;
    uint32_t idx = 0;
    while (value > 1) {
        value >>= 1;
        idx++;
    }
    return idx;
}

bool fp_utils_is_power_of_two(uint32_t value)
{
    return value > 0 && (value & (value - 1)) == 0;
}

uint32_t fp_utils_next_power_of_two(uint32_t value)
{
    if (value == 0) return 1;
    value--;
    value |= value >> 1;
    value |= value >> 2;
    value |= value >> 4;
    value |= value >> 8;
    value |= value >> 16;
    return value + 1;
}

int32_t fp_utils_strincmp(const char* a, const char* b, uint32_t n)
{
    if (!a || !b) return -1;
    for (uint32_t i = 0; i < n; i++) {
        char ca = a[i] >= 'A' && a[i] <= 'Z' ? (char)(a[i] + 32) : a[i];
        char cb = b[i] >= 'A' && b[i] <= 'Z' ? (char)(b[i] + 32) : b[i];
        if (ca != cb) return (int32_t)(ca - cb);
        if (ca == '\0') return 0;
    }
    return 0;
}

void fp_utils_strtolower(char* str, uint32_t len)
{
    if (!str) return;
    for (uint32_t i = 0; i < len && str[i] != '\0'; i++) {
        if (str[i] >= 'A' && str[i] <= 'Z')
            str[i] = (char)(str[i] + 32);
    }
}

void fp_utils_strtoupper(char* str, uint32_t len)
{
    if (!str) return;
    for (uint32_t i = 0; i < len && str[i] != '\0'; i++) {
        if (str[i] >= 'a' && str[i] <= 'z')
            str[i] = (char)(str[i] - 32);
    }
}

uint32_t fp_utils_strnlen_safe(const char* str, uint32_t max_len)
{
    if (!str) return 0;
    for (uint32_t i = 0; i < max_len; i++) {
        if (str[i] == '\0') return i;
    }
    return max_len;
}

uint32_t fp_utils_hash_fnv1a(const uint8_t* data, uint32_t length)
{
    uint32_t hash = 2166136261U;
    for (uint32_t i = 0; i < length; i++) {
        hash ^= (uint32_t)data[i];
        hash *= 16777619U;
    }
    return hash;
}

uint32_t fp_utils_hash_djb2(const uint8_t* data, uint32_t length)
{
    uint32_t hash = 5381;
    for (uint32_t i = 0; i < length; i++) {
        hash = ((hash << 5) + hash) + (uint32_t)data[i];
    }
    return hash;
}
