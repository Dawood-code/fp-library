#include "fp_utils.h"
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
