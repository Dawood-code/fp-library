#ifndef CORK_CONFIG_H
#define CORK_CONFIG_H

#include "cork/types.h"
#include "cork/buffer.h"
#include "cork/reader.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CORK_CONFIG_MAX_OPTIONS 64

typedef enum {
    CORK_OPT_INT    = 0,
    CORK_OPT_BOOL   = 1,
    CORK_OPT_STRING = 2,
    CORK_OPT_FLOAT  = 3
} cork_option_type;

typedef struct cork_option {
    char name[64];
    cork_option_type type;
    union {
        int64_t int_val;
        bool bool_val;
        char string_val[128];
        double float_val;
    } value;
    union {
        int64_t int_min;
        bool bool_default;
        char string_default[128];
        double float_min;
    } default_value;
    bool is_set;
} cork_option;

typedef struct cork_config {
    cork_option options[CORK_CONFIG_MAX_OPTIONS];
    uint32_t option_count;
    bool frozen;
    uint32_t version;
} cork_config;

cork_status cork_config_init(cork_config *cfg);
cork_status cork_config_register_int(cork_config *cfg, const char *name, int64_t default_val, int64_t min, int64_t max);
cork_status cork_config_register_bool(cork_config *cfg, const char *name, bool default_val);
cork_status cork_config_register_string(cork_config *cfg, const char *name, const char *default_val);
cork_status cork_config_register_float(cork_config *cfg, const char *name, double default_val, double min, double max);
void cork_config_freeze(cork_config *cfg);
cork_status cork_config_set_int(cork_config *cfg, const char *name, int64_t val);
cork_status cork_config_set_bool(cork_config *cfg, const char *name, bool val);
cork_status cork_config_set_string(cork_config *cfg, const char *name, const char *val);
cork_status cork_config_set_float(cork_config *cfg, const char *name, double val);
int64_t cork_config_get_int(const cork_config *cfg, const char *name);
bool cork_config_get_bool(const cork_config *cfg, const char *name);
const char *cork_config_get_string(const cork_config *cfg, const char *name);
double cork_config_get_float(const cork_config *cfg, const char *name);
cork_status cork_config_serialize(const cork_config *cfg, cork_buffer *buf);
cork_status cork_config_deserialize(cork_config *cfg, cork_reader *rd);
cork_option *cork_config_find(cork_config *cfg, const char *name);

#ifdef __cplusplus
}
#endif

#endif



/* end of config.h */


