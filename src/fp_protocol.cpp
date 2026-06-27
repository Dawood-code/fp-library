#include "fp_protocol.h"
#include "fp_session.h"
#include "fp_log.h"
#include "fp.h"
#include <stdlib.h>
#include <string.h>

static const char* state_names[] = {
    "IDLE", "AWAIT_HEADER", "AWAIT_PAYLOAD", "PROCESSING",
    "AWAIT_ACK", "ERROR"
};

const char* fp_protocol_state_string(fp_protocol_state_t state)
{
    if (state < sizeof(state_names) / sizeof(state_names[0]))
        return state_names[state];
    return "UNKNOWN";
}

/* BUG 13: Type Confusion in version handling
 * Different protocol versions have different header sizes:
 * v1/v2: 32-byte header (fp_frame_header_t)
 * v3: 40-byte header (fp_frame_header_v3_t)
 *
 * This function is supposed to return the correct header size
 * based on version, but it only checks version_major == 3.
 * It should also validate version_minor and check for a range.
 *
 * The bug: version 3 with minor version 0 uses 32-byte header
 * but this function returns 40. Version 2 with any minor also
 * returns 32 correctly, but version 65535 (0xFFFF major) is
 * treated as "other" and returns 32 - this hides some OOB.
 *
 * More importantly: fp_protocol_handle_version uses this size
 * to interpret frame fields at different offsets, causing
 * the checksum, sequence, and session_id to be read from
 * wrong positions, which cascades into other bugs.
 */
uint32_t fp_protocol_get_header_size(uint16_t version_major, uint16_t version_minor)
{
    if (version_major == 3 && version_minor >= 1) {
        return FP_HEADER_SIZE_V3;
    }

    /* BUG 13: If version_major is 0 (uninitialized/invalid),
     * this returns 32, but the actual header in the data might
     * be 40 bytes. The caller uses this to skip the header and
     * read payload, getting wrong alignment.
     */

    return FP_HEADER_SIZE;
}

fp_error_t fp_protocol_init(fp_protocol_context_t* ctx, uint32_t session_id)
{
    if (!ctx)
        return FP_ERR_INVALID_PARAM;

    memset(ctx, 0, sizeof(fp_protocol_context_t));
    ctx->state = FP_PROTO_IDLE;
    ctx->session_id = session_id;
    ctx->current_sequence = 0;
    ctx->retry_count = 0;
    return FP_OK;
}

void fp_protocol_shutdown(fp_protocol_context_t* ctx)
{
    if (!ctx)
        return;
    free(ctx->pending_buffer);
    ctx->pending_buffer = NULL;
    ctx->pending_length = 0;
    ctx->pending_capacity = 0;
    ctx->state = FP_PROTO_ERROR;
}

/* BUG 18: Use-After-Free in error unwind
 * When protocol processing encounters an error during frame handling,
 * it calls fp_protocol_shutdown which frees the pending_buffer and
 * sets state to ERROR. Then the caller (fp_protocol_process_frame)
 * tries to access ctx->session_id to log it, but ctx has been
 * partially cleaned up. More critically, if fp_session_destroy
 * is called before protocol shutdown, the session's crypto_ctx
 * (which is borrowed from security module) gets used after the
 * session is freed when protocol tries to decrypt.
 */
static void protocol_handle_error(fp_protocol_context_t* ctx, fp_error_t err)
{
    if (!ctx)
        return;

    fp_log_write_fmt(FP_LOG_LEVEL_ERROR, "Protocol error on session %u: %d",
                     ctx->session_id, err);

    /* Bug 17: Use-After-Free via log - ctx could be partially
     * freed if this is called from error unwind path where
     * session was already destroyed. ctx->session_id reads
     * freed memory.
     */

    fp_protocol_shutdown(ctx);
}

fp_error_t fp_protocol_handle_version(fp_protocol_context_t* ctx,
                                       const fp_frame_header_t* header)
{
    if (!ctx || !header)
        return FP_ERR_INVALID_PARAM;

    uint32_t hdr_size = fp_protocol_get_header_size(header->version_major,
                                                      header->version_minor);

    /* BUG 13: If the actual frame uses v3 header (40 bytes) but
     * version fields indicate otherwise (e.g., version_major=2
     * but the frame data has 40-byte layout), the hdr_size is wrong.
     * Fields parsed later will be at wrong offsets.
     *
     * For example, if version_major=3 but version_minor=0, hdr_size=32.
     * The actual frame has ext_fields at offset 32, which we now
     * interpret as the beginning of the TLV payload, corrupting
     * all subsequent parsing.
     */

    if ((header->flags & 0x00010000) && hdr_size > FP_HEADER_SIZE) {
        /* V3 extended flags - read the extra fields */
        const uint8_t* ext_fields = ((const uint8_t*)header) + FP_HEADER_SIZE;

        uint32_t seq_high = (uint32_t)ext_fields[0] |
                            ((uint32_t)ext_fields[1] << 8) |
                            ((uint32_t)ext_fields[2] << 16) |
                            ((uint32_t)ext_fields[3] << 24);

        ctx->current_sequence = (ctx->current_sequence & 0xFFFFFFFF) | ((uint64_t)seq_high << 32);
    }

    return FP_OK;
}

fp_error_t fp_protocol_handle_control(fp_protocol_context_t* ctx,
                                       const fp_parsed_frame_t* frame)
{
    if (!ctx || !frame)
        return FP_ERR_INVALID_PARAM;

    fp_log_write_fmt(FP_LOG_LEVEL_DEBUG, "Control frame on session %u, type=0x%04X",
                     ctx->session_id, frame->header.frame_type);

    if (frame->payload_len > 0 && frame->raw_payload) {
        if (frame->raw_payload[0] == 0x01) {
            ctx->state = FP_PROTO_PROCESSING;
        } else if (frame->raw_payload[0] == 0x02) {
            ctx->state = FP_PROTO_AWAIT_ACK;
        }
    }

    return FP_OK;
}

fp_error_t fp_protocol_handle_data(fp_protocol_context_t* ctx,
                                    const fp_parsed_frame_t* frame)
{
    if (!ctx || !frame)
        return FP_ERR_INVALID_PARAM;

    if (ctx->state == FP_PROTO_ERROR)
        return FP_ERR_INVALID_STATE;

    if (frame->payload_len > 0 && frame->raw_payload) {
        uint32_t new_len = ctx->pending_length + frame->payload_len;

        if (new_len > ctx->pending_capacity) {
            uint32_t new_cap = ctx->pending_capacity ? ctx->pending_capacity * 2 : 4096;
            while (new_cap < new_len)
                new_cap *= 2;

            uint8_t* new_buf = (uint8_t*)realloc(ctx->pending_buffer, new_cap);
            if (!new_buf)
                return FP_ERR_OUT_OF_MEMORY;

            ctx->pending_buffer = new_buf;
            ctx->pending_capacity = new_cap;
        }

        memcpy(ctx->pending_buffer + ctx->pending_length,
               frame->raw_payload, frame->payload_len);
        ctx->pending_length = new_len;
    }

    return FP_OK;
}

fp_error_t fp_protocol_handle_error(fp_protocol_context_t* ctx,
                                     const fp_parsed_frame_t* frame)
{
    if (!ctx || !frame)
        return FP_ERR_INVALID_PARAM;

    ctx->state = FP_PROTO_ERROR;
    return FP_OK;
}

fp_error_t fp_protocol_process_frame(fp_protocol_context_t* ctx,
                                      const uint8_t* data, uint32_t length)
{
    if (!ctx || !data)
        return FP_ERR_INVALID_PARAM;

    if (length < sizeof(fp_frame_header_t))
        return FP_ERR_BUF_TOO_SMALL;

    fp_parsed_frame_t frame;
    fp_error_t err = fp_parse_frame(data, length, &frame);
    if (err != FP_OK)
        return err;

    err = fp_protocol_handle_version(ctx, &frame.header);
    if (err != FP_OK) {
        fp_free_parsed_frame(&frame);
        return err;
    }

    switch (frame.header.frame_type) {
    case FP_FRAME_CONTROL:
        err = fp_protocol_handle_control(ctx, &frame);
        break;
    case FP_FRAME_DATA:
        err = fp_protocol_handle_data(ctx, &frame);
        break;
    case FP_FRAME_ERROR:
        err = fp_protocol_handle_error(ctx, &frame);
        break;
    default:
        fp_log_write_fmt(FP_LOG_LEVEL_DEBUG, "Unhandled frame type: 0x%04X",
                         frame.header.frame_type);
        break;
    }

    if (err != FP_OK) {
        /* BUG 18: protocol_handle_error calls shutdown which frees
         * pending_buffer. But then fp_free_parsed_frame also runs,
         * which is fine for frame, but ctx is now in ERROR state
         * and pending_buffer is NULL. A subsequent call to this
         * function would see NULL and crash. Also, the error path
         * doesn't clean up the partial frame before returning,
         * but that's handled below.
         */
        protocol_handle_error(ctx, err);
    }

    fp_free_parsed_frame(&frame);
    return err;
}

bool fp_protocol_is_error(const fp_protocol_context_t* ctx)
{
    return !ctx || ctx->state == FP_PROTO_ERROR;
}

bool fp_protocol_is_idle(const fp_protocol_context_t* ctx)
{
    return ctx && ctx->state == FP_PROTO_IDLE;
}

fp_error_t fp_protocol_reset(fp_protocol_context_t* ctx, uint32_t session_id)
{
    if (!ctx)
        return FP_ERR_INVALID_PARAM;

    fp_protocol_shutdown(ctx);
    return fp_protocol_init(ctx, session_id);
}

uint32_t fp_protocol_pending_size(const fp_protocol_context_t* ctx)
{
    return ctx ? ctx->pending_length : 0;
}

fp_error_t fp_protocol_flush_pending(fp_protocol_context_t* ctx,
                                      uint8_t* output, uint32_t* output_len)
{
    if (!ctx || !output || !output_len)
        return FP_ERR_INVALID_PARAM;

    if (*output_len < ctx->pending_length) {
        *output_len = ctx->pending_length;
        return FP_ERR_BUF_TOO_SMALL;
    }

    if (ctx->pending_length > 0 && ctx->pending_buffer) {
        memcpy(output, ctx->pending_buffer, ctx->pending_length);
        *output_len = ctx->pending_length;

        free(ctx->pending_buffer);
        ctx->pending_buffer = NULL;
        ctx->pending_length = 0;
        ctx->pending_capacity = 0;
    } else {
        *output_len = 0;
    }

    return FP_OK;
}
