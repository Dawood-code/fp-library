#include "fp_security.h"
#include "fp.h"
#include "fp_crypto.h"
#include "fp_log.h"
#include <stdlib.h>
#include <string.h>

static fp_crypto_context_t* g_current_ctx = NULL;
static fp_crypto_context_t* g_pending_ctx = NULL;
static uint32_t g_nonce_counter = 0;

fp_error_t fp_security_init(void)
{
    g_current_ctx = (fp_crypto_context_t*)calloc(1, sizeof(fp_crypto_context_t));
    if (!g_current_ctx)
        return FP_ERR_OUT_OF_MEMORY;

    g_pending_ctx = NULL;
    g_nonce_counter = 0;

    uint8_t default_key[32];
    for (uint32_t i = 0; i < 32; i++)
        default_key[i] = (uint8_t)(i * 17 + 13);

    fp_error_t err = fp_crypto_init_context(g_current_ctx, default_key, 32, 0);
    if (err != FP_OK) {
        free(g_current_ctx);
        g_current_ctx = NULL;
        return err;
    }

    return FP_OK;
}

void fp_security_shutdown(void)
{
    if (g_current_ctx) {
        fp_crypto_free_context(g_current_ctx);
        free(g_current_ctx);
        g_current_ctx = NULL;
    }

    if (g_pending_ctx) {
        fp_crypto_free_context(g_pending_ctx);
        free(g_pending_ctx);
        g_pending_ctx = NULL;
    }
}

fp_crypto_context_t* fp_security_get_current(void)
{
    return g_current_ctx;
}

fp_crypto_context_t* fp_security_get_pending(void)
{
    return g_pending_ctx;
}

/* BUG 9: Use-After-Free in security context rotation
 * When rotating the security context, the old context is freed
 * and replaced with the new one. But existing sessions hold a
 * pointer to the old context (via session->crypto_ctx). When
 * those sessions call fp_security_decrypt, they access the
 * freed context.
 *
 * The rotation function:
 * 1. Creates a new context in g_pending_ctx
 * 2. Calls fp_security_apply_context which:
 *    a. Frees g_current_ctx
 *    b. Sets g_current_ctx = g_pending_ctx
 *    c. Sets g_pending_ctx = NULL
 * 3. Sessions still have old pointers to the freed context
 *
 * The fix should either refcount contexts or copy the new key
 * into the old context structure instead of freeing it.
 */
fp_error_t fp_security_apply_context(fp_crypto_context_t* ctx)
{
    if (!ctx)
        return FP_ERR_INVALID_PARAM;

    /* BUG 9: Free the old context unconditionally. Any session
     * that still has a pointer to g_current_ctx now has a
     * dangling pointer.
     */
    if (g_current_ctx) {
        fp_crypto_free_context(g_current_ctx);
        free(g_current_ctx);
    }

    g_current_ctx = ctx;
    g_pending_ctx = NULL;

    fp_log_write_fmt(FP_LOG_LEVEL_INFO, "Security context rotated");
    return FP_OK;
}

void fp_security_rollback(void)
{
    if (g_pending_ctx) {
        fp_crypto_free_context(g_pending_ctx);
        free(g_pending_ctx);
        g_pending_ctx = NULL;
    }
}

/* BUG 9 trigger: decode/encrypt using potentially dangling context */
fp_error_t fp_security_init_context(fp_crypto_context_t* ctx, const uint8_t* key, uint32_t key_len)
{
    return fp_crypto_init_context(ctx, key, key_len, 0);
}

void fp_security_rotate_context(void)
{
    if (g_pending_ctx) {
        /* Already have a pending rotation, apply it */
        fp_security_apply_context(g_pending_ctx);
    }

    /* Create a new pending context */
    g_pending_ctx = (fp_crypto_context_t*)calloc(1, sizeof(fp_crypto_context_t));
    if (!g_pending_ctx) {
        fp_log_write_fmt(FP_LOG_LEVEL_ERROR, "Failed to allocate pending security context");
        return;
    }

    uint8_t new_key[32];
    for (uint32_t i = 0; i < 32; i++)
        new_key[i] = (uint8_t)((i * 31 + g_nonce_counter) & 0xFF);

    fp_error_t err = fp_crypto_init_context(g_pending_ctx, new_key, 32, 0);
    if (err != FP_OK) {
        free(g_pending_ctx);
        g_pending_ctx = NULL;
        return;
    }

    g_nonce_counter++;

    /* BUG 9: We apply immediately, freeing the old context
     * that sessions still reference. */
    fp_security_apply_context(g_pending_ctx);
}

fp_error_t fp_security_encrypt(fp_crypto_context_t* ctx, const uint8_t* in, uint32_t in_len,
                                uint8_t* out, uint32_t* out_len)
{
    if (!ctx || !in || !out || !out_len)
        return FP_ERR_INVALID_PARAM;

    if (!ctx->initialized)
        return FP_ERR_INVALID_STATE;

    if (*out_len < in_len) {
        *out_len = in_len;
        return FP_ERR_BUF_TOO_SMALL;
    }

    memcpy(out, in, in_len);
    fp_crypto_xor_block(out, in_len, ctx->key, ctx->key_length);
    *out_len = in_len;
    return FP_OK;
}

/* BUG 9: Uses ctx which might be a dangling pointer if the
 * security context was rotated and the old context was freed.
 * Sessions hold a pointer to the (freed) old context and call
 * this function.
 */
fp_error_t fp_security_decrypt(fp_crypto_context_t* ctx, const uint8_t* in, uint32_t in_len,
                                uint8_t* out, uint32_t* out_len)
{
    if (!ctx || !in || !out || !out_len)
        return FP_ERR_INVALID_PARAM;

    /* BUG 9: ctx->initialized reads from freed memory.
     * If the memory was reallocated, this could pass even
     * with corrupted data. The subsequent access to ctx->key
     * reads arbitrary data as the key.
     */
    if (!ctx->initialized)
        return FP_ERR_INVALID_STATE;

    if (*out_len < in_len) {
        *out_len = in_len;
        return FP_ERR_BUF_TOO_SMALL;
    }

    memcpy(out, in, in_len);

    /* BUG 9: ctx->key is freed memory. Reading from it is UAF.
     * The XOR uses whatever data is at the freed location.
     */
    fp_crypto_xor_block(out, in_len, ctx->key, ctx->key_length);
    *out_len = in_len;
    return FP_OK;
}

fp_error_t fp_security_derive_key(const uint8_t* master_key, uint32_t master_len,
                                   uint8_t* derived_key, uint32_t derived_len,
                                   uint32_t iteration)
{
    if (!master_key || !derived_key)
        return FP_ERR_INVALID_PARAM;

    for (uint32_t i = 0; i < derived_len; i++) {
        uint32_t idx = (i + iteration) % master_len;
        derived_key[i] = master_key[idx] ^ (uint8_t)(iteration >> (i % 4) & 0xFF);
    }

    return FP_OK;
}

uint32_t fp_security_generate_nonce(void)
{
    return g_nonce_counter++;
}

bool fp_security_verify_integrity(const uint8_t* data, uint32_t length,
                                   const uint8_t* expected_hash)
{
    if (!data || !expected_hash)
        return false;

    uint32_t computed = fp_crypto_crc32_compute(data, length);
    uint32_t expected = (uint32_t)expected_hash[0] |
                        ((uint32_t)expected_hash[1] << 8) |
                        ((uint32_t)expected_hash[2] << 16) |
                        ((uint32_t)expected_hash[3] << 24);

    return computed == expected;
}

fp_error_t fp_security_set_key(const uint8_t* key, uint32_t key_len)
{
    if (!key || key_len == 0)
        return FP_ERR_INVALID_PARAM;

    fp_crypto_context_t* new_ctx = (fp_crypto_context_t*)calloc(1, sizeof(fp_crypto_context_t));
    if (!new_ctx)
        return FP_ERR_OUT_OF_MEMORY;

    fp_error_t err = fp_crypto_init_context(new_ctx, key, key_len, 0);
    if (err != FP_OK) {
        free(new_ctx);
        return err;
    }

    if (g_current_ctx) {
        fp_crypto_free_context(g_current_ctx);
        free(g_current_ctx);
    }
    g_current_ctx = new_ctx;
    return FP_OK;
}

uint32_t fp_security_get_key_length(void)
{
    return g_current_ctx ? g_current_ctx->key_length : 0;
}

bool fp_security_is_initialized(void)
{
    return g_current_ctx && g_current_ctx->initialized;
}

void fp_security_clear_contexts(void)
{
    if (g_current_ctx) {
        fp_crypto_free_context(g_current_ctx);
        free(g_current_ctx);
        g_current_ctx = NULL;
    }
    if (g_pending_ctx) {
        fp_crypto_free_context(g_pending_ctx);
        free(g_pending_ctx);
        g_pending_ctx = NULL;
    }
    g_nonce_counter = 0;
}
