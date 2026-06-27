#ifndef FP_CONFIG_H
#define FP_CONFIG_H

#include "fp_types.h"

#ifdef __cplusplus
extern "C" {
#endif

fp_error_t fp_config_init(void);
void fp_config_shutdown(void);

fp_error_t fp_config_parse(const uint8_t* data, uint32_t length, fp_config_t* config);
void fp_config_apply(const fp_config_t* config);

fp_error_t fp_config_merge(fp_config_t* dest, const fp_config_t* src);

const char* fp_config_get_param(const char* key);
void fp_config_set_defaults(fp_config_t* config);

void fp_config_set_max_sessions(uint32_t max);
void fp_config_set_timeout(uint32_t timeout_ms);
void fp_config_set_keepalive(uint32_t keepalive_ms);
uint32_t fp_config_get_max_sessions(void);
uint32_t fp_config_get_timeout(void);
uint32_t fp_config_get_keepalive(void);
bool fp_config_is_feature_enabled(uint64_t feature_bit);
void fp_config_enable_feature(uint64_t feature_bit);
void fp_config_disable_feature(uint64_t feature_bit);

#ifdef __cplusplus
}
#endif

#endif
