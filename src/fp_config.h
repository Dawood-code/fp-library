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

#ifdef __cplusplus
}
#endif

#endif
