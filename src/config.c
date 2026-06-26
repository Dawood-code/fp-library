#include "cork/config.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

cork_status cork_config_init(cork_config *cfg) {
    memset(cfg, 0, sizeof(*cfg));
    cfg->frozen = false;
    cfg->version = 1;
    return CORK_OK;
}

cork_option *cork_config_find(cork_config *cfg, const char *name) {
    for (uint32_t i = 0; i < cfg->option_count; i++) {
        if (strcmp(cfg->options[i].name, name) == 0) {
            return &cfg->options[i];
        }
    }
    return NULL;
}

static cork_status cork_config_register(cork_config *cfg, const char *name, cork_option_type type) {
    if (cfg->frozen) return CORK_ERR_STATE;
    if (cfg->option_count >= CORK_CONFIG_MAX_OPTIONS) return CORK_ERR_OVERFLOW;
    if (cork_config_find(cfg, name)) return CORK_ERR_INVALID;

    cork_option *opt = &cfg->options[cfg->option_count];
    strncpy(opt->name, name, sizeof(opt->name) - 1);
    opt->type = type;
    opt->is_set = false;
    cfg->option_count++;
    return CORK_OK;
}

cork_status cork_config_register_int(cork_config *cfg, const char *name, int64_t default_val, int64_t min, int64_t max) {
    cork_status status = cork_config_register(cfg, name, CORK_OPT_INT);
    if (status != CORK_OK) return status;
    cork_option *opt = &cfg->options[cfg->option_count - 1];
    opt->default_value.int_min = min;
    opt->value.int_val = default_val;
    return CORK_OK;
}

cork_status cork_config_register_bool(cork_config *cfg, const char *name, bool default_val) {
    cork_status status = cork_config_register(cfg, name, CORK_OPT_BOOL);
    if (status != CORK_OK) return status;
    cork_option *opt = &cfg->options[cfg->option_count - 1];
    opt->default_value.bool_default = default_val;
    opt->value.bool_val = default_val;
    return CORK_OK;
}

cork_status cork_config_register_string(cork_config *cfg, const char *name, const char *default_val) {
    cork_status status = cork_config_register(cfg, name, CORK_OPT_STRING);
    if (status != CORK_OK) return status;
    cork_option *opt = &cfg->options[cfg->option_count - 1];
    if (default_val) {
        strncpy(opt->default_value.string_default, default_val, sizeof(opt->default_value.string_default) - 1);
        strncpy(opt->value.string_val, default_val, sizeof(opt->value.string_val) - 1);
    }
    return CORK_OK;
}

cork_status cork_config_register_float(cork_config *cfg, const char *name, double default_val, double min, double max) {
    cork_status status = cork_config_register(cfg, name, CORK_OPT_FLOAT);
    if (status != CORK_OK) return status;
    cork_option *opt = &cfg->options[cfg->option_count - 1];
    opt->default_value.float_min = min;
    opt->value.float_val = default_val;
    return CORK_OK;
}

void cork_config_freeze(cork_config *cfg) {
    cfg->frozen = true;
}

cork_status cork_config_set_int(cork_config *cfg, const char *name, int64_t val) {
    cork_option *opt = cork_config_find(cfg, name);
    if (!opt || opt->type != CORK_OPT_INT) return CORK_ERR_NOT_FOUND;
    opt->value.int_val = val;
    opt->is_set = true;
    return CORK_OK;
}

cork_status cork_config_set_bool(cork_config *cfg, const char *name, bool val) {
    cork_option *opt = cork_config_find(cfg, name);
    if (!opt || opt->type != CORK_OPT_BOOL) return CORK_ERR_NOT_FOUND;
    opt->value.bool_val = val;
    opt->is_set = true;
    return CORK_OK;
}

cork_status cork_config_set_string(cork_config *cfg, const char *name, const char *val) {
    cork_option *opt = cork_config_find(cfg, name);
    if (!opt || opt->type != CORK_OPT_STRING) return CORK_ERR_NOT_FOUND;
    if (val) strncpy(opt->value.string_val, val, sizeof(opt->value.string_val) - 1);
    opt->is_set = true;
    return CORK_OK;
}

cork_status cork_config_set_float(cork_config *cfg, const char *name, double val) {
    cork_option *opt = cork_config_find(cfg, name);
    if (!opt || opt->type != CORK_OPT_FLOAT) return CORK_ERR_NOT_FOUND;
    opt->value.float_val = val;
    opt->is_set = true;
    return CORK_OK;
}

int64_t cork_config_get_int(const cork_config *cfg, const char *name) {
    cork_option *opt = cork_config_find((cork_config *)cfg, name);
    if (!opt || opt->type != CORK_OPT_INT) return 0;
    return opt->value.int_val;
}

bool cork_config_get_bool(const cork_config *cfg, const char *name) {
    cork_option *opt = cork_config_find((cork_config *)cfg, name);
    if (!opt || opt->type != CORK_OPT_BOOL) return false;
    return opt->value.bool_val;
}

const char *cork_config_get_string(const cork_config *cfg, const char *name) {
    cork_option *opt = cork_config_find((cork_config *)cfg, name);
    if (!opt || opt->type != CORK_OPT_STRING) return "";
    return opt->value.string_val;
}

double cork_config_get_float(const cork_config *cfg, const char *name) {
    cork_option *opt = cork_config_find((cork_config *)cfg, name);
    if (!opt || opt->type != CORK_OPT_FLOAT) return 0.0;
    return opt->value.float_val;
}

cork_status cork_config_serialize(const cork_config *cfg, cork_buffer *buf) {
    cork_status status = cork_buffer_write_uint32(buf, cfg->version);
    if (status != CORK_OK) return status;
    cork_buffer_write_uint32(buf, cfg->option_count);
    for (uint32_t i = 0; i < cfg->option_count; i++) {
        cork_option *opt = (cork_option *)&cfg->options[i];
        cork_buffer_write_varint(buf, (uint32_t)strlen(opt->name));
        cork_buffer_write_bytes(buf, opt->name, (uint32_t)strlen(opt->name));
        cork_buffer_write_varint(buf, opt->type);
        cork_buffer_write_varint(buf, opt->is_set ? 1 : 0);
        switch (opt->type) {
            case CORK_OPT_INT:
                cork_buffer_write_varint(buf, (uint64_t)opt->value.int_val);
                cork_buffer_write_varint(buf, (uint64_t)opt->default_value.int_min);
                break;
            case CORK_OPT_BOOL:
                cork_buffer_write_varint(buf, opt->value.bool_val ? 1 : 0);
                break;
            case CORK_OPT_STRING:
                cork_buffer_write_varint(buf, (uint32_t)strlen(opt->value.string_val));
                cork_buffer_write_bytes(buf, opt->value.string_val, (uint32_t)strlen(opt->value.string_val));
                break;
            case CORK_OPT_FLOAT: {
                uint64_t tmp;
                memcpy(&tmp, &opt->value.float_val, 8);
                cork_buffer_write_uint64(buf, tmp);
                memcpy(&tmp, &opt->default_value.float_min, 8);
                cork_buffer_write_uint64(buf, tmp);
                break;
            }
            default: break;
        }
    }
    return CORK_OK;
}

cork_status cork_config_deserialize(cork_config *cfg, cork_reader *rd) {
    uint64_t ver, count;
    cork_status status = cork_reader_read_varint(rd, &ver);
    if (status != CORK_OK) return status;
    cfg->version = (uint32_t)ver;
    status = cork_reader_read_varint(rd, &count);
    if (status != CORK_OK) return status;
    for (uint64_t i = 0; i < count; i++) {
        uint64_t name_len;
        cork_reader_read_varint(rd, &name_len);
        const char *name = (const char *)cork_reader_current_ptr(rd);
        cork_reader_skip(rd, (uint32_t)name_len);
        char name_buf[128];
        uint32_t cpylen = name_len < 127 ? (uint32_t)name_len : 127;
        memcpy(name_buf, name, cpylen);
        name_buf[cpylen] = '\0';
        uint64_t type, isset;
        cork_reader_read_varint(rd, &type);
        cork_reader_read_varint(rd, &isset);
        if (type == CORK_OPT_INT) {
            cork_config_register_int(cfg, name_buf, 0, 0, 0);
            if (isset) { uint64_t v; cork_reader_read_varint(rd, &v); cork_config_set_int(cfg, name_buf, (int64_t)v); }
        } else if (type == CORK_OPT_BOOL) {
            cork_config_register_bool(cfg, name_buf, false);
            if (isset) { uint64_t v; cork_reader_read_varint(rd, &v); cork_config_set_bool(cfg, name_buf, v != 0); }
        } else if (type == CORK_OPT_STRING) {
            cork_config_register_string(cfg, name_buf, "");
            if (isset) { uint64_t sl; cork_reader_read_varint(rd, &sl); cork_config_set_string(cfg, name_buf, (const char *)cork_reader_current_ptr(rd)); cork_reader_skip(rd, (uint32_t)sl); }
        } else if (type == CORK_OPT_FLOAT) {
            cork_config_register_float(cfg, name_buf, 0, 0, 0);
        }
    }
    return CORK_OK;
}

void cork_config_reset(cork_config *cfg) {
    cfg->option_count = 0;
    cfg->frozen = false;
    cfg->version = 1;
}

cork_status cork_config_validate(const cork_config *cfg) {
    for (uint32_t i = 0; i < cfg->option_count; i++) {
        const cork_option *opt = &cfg->options[i];
        if (opt->type == CORK_OPT_INT) {
            if (opt->value.int_val < opt->default_value.int_min) return CORK_ERR_INVALID;
        }
        if (opt->type == CORK_OPT_FLOAT) {
            if (opt->value.float_val < opt->default_value.float_min) return CORK_ERR_INVALID;
        }
    }
    return CORK_OK;
}

cork_status cork_config_copy(cork_config *dst, const cork_config *src) {
    cork_config_reset(dst);
    for (uint32_t i = 0; i < src->option_count; i++) {
        const cork_option *opt = &src->options[i];
        switch (opt->type) {
            case CORK_OPT_INT:
                cork_config_register_int(dst, opt->name, opt->value.int_val, opt->default_value.int_min, 0);
                break;
            case CORK_OPT_BOOL:
                cork_config_register_bool(dst, opt->name, opt->value.bool_val);
                break;
            case CORK_OPT_STRING:
                cork_config_register_string(dst, opt->name, opt->value.string_val);
                break;
            case CORK_OPT_FLOAT:
                cork_config_register_float(dst, opt->name, opt->value.float_val, opt->default_value.float_min, 0);
                break;
        }
    }
    dst->frozen = src->frozen;
    dst->version = src->version;
    return CORK_OK;
}

uint32_t cork_config_get_option_count(const cork_config *cfg) {
    return cfg->option_count;
}

const cork_option *cork_config_get_option(const cork_config *cfg, uint32_t index) {
    if (index >= cfg->option_count) return NULL;
    return &cfg->options[index];
}

bool cork_config_is_frozen(const cork_config *cfg) {
    return cfg->frozen;
}

void cork_config_set_defaults(cork_config *cfg) {
    for (uint32_t i = 0; i < cfg->option_count; i++) {
        cork_option *opt = &cfg->options[i];
        if (!opt->is_set) {
            switch (opt->type) {
                case CORK_OPT_INT: opt->value.int_val = 0; break;
                case CORK_OPT_BOOL: opt->value.bool_val = false; break;
                case CORK_OPT_STRING: opt->value.string_val[0] = '\0'; break;
                case CORK_OPT_FLOAT: opt->value.float_val = 0; break;
            }
        }
    }
}

uint32_t cork_config_get_version(const cork_config *cfg) {
    return cfg->version;
}

bool cork_config_is_set(const cork_config *cfg, const char *name) {
    cork_option *opt = cork_config_find((cork_config *)cfg, name);
    return opt && opt->is_set;
}



/* end of config.c */
