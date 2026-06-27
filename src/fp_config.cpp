#include "fp_config.h"
#include "fp.h"
#include "fp_log.h"
#include <stdlib.h>
#include <string.h>

static fp_config_t* g_active_config = NULL;
static bool g_config_locked = false;

fp_error_t fp_config_init(void)
{
    if (g_active_config) {
        free(g_active_config);
        g_active_config = NULL;
    }

    g_active_config = (fp_config_t*)calloc(1, sizeof(fp_config_t));
    if (!g_active_config)
        return FP_ERR_OUT_OF_MEMORY;

    fp_config_set_defaults(g_active_config);
    g_config_locked = false;
    return FP_OK;
}

void fp_config_shutdown(void)
{
    free(g_active_config);
    g_active_config = NULL;
    g_config_locked = false;
}

void fp_config_set_defaults(fp_config_t* config)
{
    if (!config)
        return;

    config->config_id = 0;
    config->version = 1;
    config->max_sessions = FP_MAX_SESSIONS;
    config->timeout_ms = FP_SESSION_TIMEOUT;
    config->keepalive_ms = FP_KEEPALIVE_INTERVAL;
    config->fragment_timeout_ms = FP_FRAGMENT_TIMEOUT;
    config->max_payload_size = FP_MAX_PACKET_SIZE;
    config->compression_level = 1;
    config->cipher_algo = FP_CIPHER_AES256;
    config->log_level = FP_LOG_LEVEL_INFO;
    config->flags = 0x00000001;
    config->features = 0x0000000000000001ULL;
    memset(config->reserved, 0, sizeof(config->reserved));
}

const fp_config_t* fp_config_get_active(void)
{
    return g_active_config;
}

fp_error_t fp_config_parse(const uint8_t* data, uint32_t length, fp_config_t* config)
{
    if (!data || !config)
        return FP_ERR_INVALID_PARAM;

    if (length < 4)
        return FP_ERR_BUF_TOO_SMALL;

    uint32_t offset = 0;

    config->config_id = (uint32_t)data[offset] |
                        ((uint32_t)data[offset + 1] << 8) |
                        ((uint32_t)data[offset + 2] << 16) |
                        ((uint32_t)data[offset + 3] << 24);
    offset += 4;

    if (offset + 4 <= length) {
        config->version = (uint32_t)data[offset] |
                          ((uint32_t)data[offset + 1] << 8) |
                          ((uint32_t)data[offset + 2] << 16) |
                          ((uint32_t)data[offset + 3] << 24);
        offset += 4;
    }

    if (offset + 4 <= length) {
        config->max_sessions = (uint32_t)data[offset] |
                                ((uint32_t)data[offset + 1] << 8) |
                                ((uint32_t)data[offset + 2] << 16) |
                                ((uint32_t)data[offset + 3] << 24);
        offset += 4;
    }

    if (offset + 4 <= length) {
        config->timeout_ms = (uint32_t)data[offset] |
                              ((uint32_t)data[offset + 1] << 8) |
                              ((uint32_t)data[offset + 2] << 16) |
                              ((uint32_t)data[offset + 3] << 24);
        offset += 4;
    }

    if (offset + 4 <= length) {
        config->keepalive_ms = (uint32_t)data[offset] |
                                ((uint32_t)data[offset + 1] << 8) |
                                ((uint32_t)data[offset + 2] << 16) |
                                ((uint32_t)data[offset + 3] << 24);
        offset += 4;
    }

    if (offset + 4 <= length) {
        config->fragment_timeout_ms = (uint32_t)data[offset] |
                                       ((uint32_t)data[offset + 1] << 8) |
                                       ((uint32_t)data[offset + 2] << 16) |
                                       ((uint32_t)data[offset + 3] << 24);
        offset += 4;
    }

    if (offset + 4 <= length) {
        config->max_payload_size = (uint32_t)data[offset] |
                                    ((uint32_t)data[offset + 1] << 8) |
                                    ((uint32_t)data[offset + 2] << 16) |
                                    ((uint32_t)data[offset + 3] << 24);
        offset += 4;
    }

    if (offset + 4 <= length) {
        config->compression_level = (uint32_t)data[offset] |
                                     ((uint32_t)data[offset + 1] << 8) |
                                     ((uint32_t)data[offset + 2] << 16) |
                                     ((uint32_t)data[offset + 3] << 24);
        offset += 4;
    }

    if (offset + 4 <= length) {
        config->cipher_algo = (uint32_t)data[offset] |
                               ((uint32_t)data[offset + 1] << 8) |
                               ((uint32_t)data[offset + 2] << 16) |
                               ((uint32_t)data[offset + 3] << 24);
        offset += 4;
    }

    if (offset + 4 <= length) {
        config->log_level = (uint32_t)data[offset] |
                             ((uint32_t)data[offset + 1] << 8) |
                             ((uint32_t)data[offset + 2] << 16) |
                             ((uint32_t)data[offset + 3] << 24);
        offset += 4;
    }

    if (offset + 4 <= length) {
        config->flags = (uint32_t)data[offset] |
                         ((uint32_t)data[offset + 1] << 8) |
                         ((uint32_t)data[offset + 2] << 16) |
                         ((uint32_t)data[offset + 3] << 24);
        offset += 4;
    }

    if (offset + 8 <= length) {
        config->features = (uint64_t)data[offset] |
                            ((uint64_t)data[offset + 1] << 8) |
                            ((uint64_t)data[offset + 2] << 16) |
                            ((uint64_t)data[offset + 3] << 24) |
                            ((uint64_t)data[offset + 4] << 32) |
                            ((uint64_t)data[offset + 5] << 40) |
                            ((uint64_t)data[offset + 6] << 48) |
                            ((uint64_t)data[offset + 7] << 56);
        offset += 8;
    }

    if (offset < length) {
        uint32_t copy = length - offset;
        if (copy > sizeof(config->reserved))
            copy = sizeof(config->reserved);
        memcpy(config->reserved, data + offset, copy);
    }

    return FP_OK;
}

void fp_config_apply(const fp_config_t* config)
{
    if (!config || !g_active_config)
        return;

    memcpy(g_active_config, config, sizeof(fp_config_t));
    fp_log_write_fmt(FP_LOG_LEVEL_INFO, "Config applied: id=%u version=%u",
                     config->config_id, config->version);
}

fp_error_t fp_config_load(const uint8_t* data, uint32_t length)
{
    if (!data)
        return FP_ERR_INVALID_PARAM;

    fp_config_t* new_config = (fp_config_t*)calloc(1, sizeof(fp_config_t));
    if (!new_config)
        return FP_ERR_OUT_OF_MEMORY;

    fp_error_t err = fp_config_parse(data, length, new_config);
    if (err != FP_OK) {
        free(new_config);
        return err;
    }

    if (g_active_config)
        free(g_active_config);

    g_active_config = new_config;
    return FP_OK;
}

/* BUG 7: Double-Free in config reload
 * When reloading, if the reload fails mid-way, this function tries
 * to restore the old config. However, the error path calls
 * fp_config_merge which modifies the old config in-place, then
 * restores it. If merge fails, both old and new config may share
 * pointers (if config had heap-allocated fields in the future),
 * leading to double-free when both are freed.
 *
 * More concretely: the function takes a config, merges it into
 * the active config, but if merge modifies fields that were
 * previously allocated, the rollback logic creates a situation
 * where both configs reference the same memory.
 *
 * Current bug: if fp_config_parse succeeds but the config is
 * invalid (e.g., max_sessions = 0), we apply it anyway. Then
 * on the next reload that fails, the old config was already
 * freed, but we try to use it.
 */
fp_error_t fp_config_reload(const uint8_t* data, uint32_t length)
{
    if (!data)
        return FP_ERR_INVALID_PARAM;

    fp_config_t* old_config = g_active_config;

    fp_config_t* new_config = (fp_config_t*)malloc(sizeof(fp_config_t));
    if (!new_config)
        return FP_ERR_OUT_OF_MEMORY;

    fp_error_t err = fp_config_parse(data, length, new_config);
    if (err != FP_OK) {
        free(new_config);
        return err;
    }

    /* BUG 7: If merge fails (e.g., incompatible versions), we
     * free new_config but old_config is still pointing to the
     * same fp_config_t. However, if apply was partially done
     * (e.g., via config_merge that modifies old_config in-place
     * before failing), old_config is corrupted.
     *
     * Even without merge, if config_parse partially overwrites
     * new_config but parsing succeeds, we swap to new config.
     * But new_config->reserved might contain garbage that was
     * copied from data beyond the parsed fields, and applying
     * this config may set invalid state. Then on subsequent
     * reload that fails, we've lost good state.
     */
    fp_config_merge(old_config, new_config);

    g_active_config = new_config;
    free(old_config);

    fp_log_write_fmt(FP_LOG_LEVEL_INFO, "Config reloaded: id=%u", new_config->config_id);
    return FP_OK;
}

fp_error_t fp_config_merge(fp_config_t* dest, const fp_config_t* src)
{
    if (!dest || !src)
        return FP_ERR_INVALID_PARAM;

    if (src->version > dest->version + 1) {
        fp_log_write_fmt(FP_LOG_LEVEL_WARN, "Config version mismatch: dest=%u src=%u",
                         dest->version, src->version);
        return FP_ERR_BAD_VERSION;
    }

    if (src->config_id != 0)
        dest->config_id = src->config_id;

    if (src->max_sessions != 0)
        dest->max_sessions = src->max_sessions;

    if (src->timeout_ms != 0)
        dest->timeout_ms = src->timeout_ms;

    if (src->keepalive_ms != 0)
        dest->keepalive_ms = src->keepalive_ms;

    if (src->max_payload_size != 0)
        dest->max_payload_size = src->max_payload_size;

    dest->flags |= src->flags;
    dest->features |= src->features;

    return FP_OK;
}

const char* fp_config_get_param(const char* key)
{
    (void)key;
    return NULL;
}

void fp_config_set_max_sessions(uint32_t max)
{
    if (g_active_config)
        g_active_config->max_sessions = max;
}

void fp_config_set_timeout(uint32_t timeout_ms)
{
    if (g_active_config)
        g_active_config->timeout_ms = timeout_ms;
}

void fp_config_set_keepalive(uint32_t keepalive_ms)
{
    if (g_active_config)
        g_active_config->keepalive_ms = keepalive_ms;
}

uint32_t fp_config_get_max_sessions(void)
{
    return g_active_config ? g_active_config->max_sessions : FP_MAX_SESSIONS;
}

uint32_t fp_config_get_timeout(void)
{
    return g_active_config ? g_active_config->timeout_ms : FP_SESSION_TIMEOUT;
}

uint32_t fp_config_get_keepalive(void)
{
    return g_active_config ? g_active_config->keepalive_ms : FP_KEEPALIVE_INTERVAL;
}

bool fp_config_is_feature_enabled(uint64_t feature_bit)
{
    return g_active_config && (g_active_config->features & feature_bit) != 0;
}

void fp_config_enable_feature(uint64_t feature_bit)
{
    if (g_active_config)
        g_active_config->features |= feature_bit;
}

void fp_config_disable_feature(uint64_t feature_bit)
{
    if (g_active_config)
        g_active_config->features &= ~feature_bit;
}
