#include "fp.h"
#include "fp_crypto.h"
#include "fp_session.h"
#include "fp_stream.h"
#include "fp_fragment.h"
#include "fp_security.h"
#include "fp_config.h"
#include "fp_compression.h"
#include "fp_log.h"
#include "fp_utils.h"
#include <stdlib.h>
#include <string.h>

static bool g_initialized = false;

fp_error_t fp_init(void)
{
    if (g_initialized)
        return FP_ERR_ALREADY_EXISTS;

    fp_log_init(FP_LOG_LEVEL_INFO);
    fp_log_write_fmt(FP_LOG_LEVEL_INFO, "Fenir Protocol Library v%d.%d initializing",
                     FP_VERSION_MAJOR, FP_VERSION_MINOR);

    fp_error_t err;

    err = fp_crypto_crc32_init();
    if (err != FP_OK) {
        fp_log_write_fmt(FP_LOG_LEVEL_ERROR, "CRC32 init failed: %d", err);
        return err;
    }

    err = fp_config_init();
    if (err != FP_OK) {
        fp_log_write_fmt(FP_LOG_LEVEL_ERROR, "Config init failed: %d", err);
        return err;
    }

    err = fp_session_manager_init();
    if (err != FP_OK) {
        fp_log_write_fmt(FP_LOG_LEVEL_ERROR, "Session manager init failed: %d", err);
        fp_config_shutdown();
        return err;
    }

    err = fp_stream_init();
    if (err != FP_OK) {
        fp_log_write_fmt(FP_LOG_LEVEL_ERROR, "Stream init failed: %d", err);
        fp_session_manager_shutdown();
        fp_config_shutdown();
        return err;
    }

    err = fp_fragment_init();
    if (err != FP_OK) {
        fp_log_write_fmt(FP_LOG_LEVEL_ERROR, "Fragment init failed: %d", err);
        fp_stream_shutdown();
        fp_session_manager_shutdown();
        fp_config_shutdown();
        return err;
    }

    err = fp_security_init();
    if (err != FP_OK) {
        fp_log_write_fmt(FP_LOG_LEVEL_ERROR, "Security init failed: %d", err);
        fp_fragment_shutdown();
        fp_stream_shutdown();
        fp_session_manager_shutdown();
        fp_config_shutdown();
        return err;
    }

    err = fp_compression_init();
    if (err != FP_OK) {
        fp_log_write_fmt(FP_LOG_LEVEL_ERROR, "Compression init failed: %d", err);
        fp_security_shutdown();
        fp_fragment_shutdown();
        fp_stream_shutdown();
        fp_session_manager_shutdown();
        fp_config_shutdown();
        return err;
    }

    err = fp_async_init();
    if (err != FP_OK) {
        fp_log_write_fmt(FP_LOG_LEVEL_ERROR, "Async dispatcher init failed: %d", err);
        fp_compression_shutdown();
        fp_security_shutdown();
        fp_fragment_shutdown();
        fp_stream_shutdown();
        fp_session_manager_shutdown();
        fp_config_shutdown();
        return err;
    }

    g_initialized = true;
    fp_log_write_fmt(FP_LOG_LEVEL_INFO, "Fenir Protocol Library initialized successfully");
    return FP_OK;
}

void fp_shutdown(void)
{
    if (!g_initialized)
        return;

    fp_log_write_fmt(FP_LOG_LEVEL_INFO, "Fenir Protocol Library shutting down");

    fp_async_shutdown();
    fp_compression_shutdown();
    fp_security_shutdown();
    fp_fragment_shutdown();
    fp_stream_shutdown();
    fp_session_manager_shutdown();
    fp_config_shutdown();
    fp_log_shutdown();

    g_initialized = false;
}
