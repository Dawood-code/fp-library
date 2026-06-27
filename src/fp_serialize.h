#ifndef FP_SERIALIZE_H
#define FP_SERIALIZE_H

#include "fp_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FP_SERIALIZE_MAX_DEPTH 32
#define FP_SERIALIZE_MAX_FIELDS 128

typedef enum {
    FP_FIELD_UINT8,
    FP_FIELD_UINT16,
    FP_FIELD_UINT32,
    FP_FIELD_UINT64,
    FP_FIELD_INT8,
    FP_FIELD_INT16,
    FP_FIELD_INT32,
    FP_FIELD_INT64,
    FP_FIELD_BYTES,
    FP_FIELD_STRING,
    FP_FIELD_STRUCT,
    FP_FIELD_ARRAY_U8,
    FP_FIELD_ARRAY_U16,
    FP_FIELD_ARRAY_U32,
    FP_FIELD_FLAGS
} fp_field_type_t;

typedef struct {
    const char* name;
    fp_field_type_t type;
    uint32_t offset;
    uint32_t count;
    uint32_t flags;
    uint32_t validation_min;
    uint32_t validation_max;
} fp_field_descriptor_t;

typedef struct {
    const fp_field_descriptor_t* fields;
    uint32_t field_count;
    uint32_t total_size;
    uint32_t version;
} fp_struct_layout_t;

typedef struct {
    const uint8_t* data;
    uint32_t length;
    uint32_t offset;
    fp_error_t last_error;
    uint32_t error_offset;
} fp_deserialize_state_t;

typedef struct {
    uint8_t* data;
    uint32_t length;
    uint32_t capacity;
    uint32_t offset;
    fp_error_t last_error;
} fp_serialize_state_t;

fp_error_t fp_serialize_layout_init(fp_struct_layout_t* layout,
                                     const fp_field_descriptor_t* fields,
                                     uint32_t field_count);

bool fp_serialize_field_is_valid(const fp_field_descriptor_t* field);
uint32_t fp_serialize_field_size(const fp_field_descriptor_t* field);

void fp_deserialize_state_init(fp_deserialize_state_t* state,
                                const uint8_t* data, uint32_t length);
void fp_serialize_state_init(fp_serialize_state_t* state,
                              uint8_t* buffer, uint32_t capacity);

fp_error_t fp_deserialize_struct(fp_deserialize_state_t* state,
                                  const fp_struct_layout_t* layout, void* output);
fp_error_t fp_serialize_struct(fp_serialize_state_t* state,
                                const fp_struct_layout_t* layout, const void* input);

fp_error_t fp_deserialize_field(fp_deserialize_state_t* state,
                                 const fp_field_descriptor_t* field, void* output);
fp_error_t fp_serialize_field(fp_serialize_state_t* state,
                               const fp_field_descriptor_t* field, const void* input);

uint32_t fp_deserialize_remaining(const fp_deserialize_state_t* state);
uint32_t fp_serialize_written(const fp_serialize_state_t* state);

bool fp_deserialize_validate_crc(const fp_deserialize_state_t* state);
void fp_serialize_append_crc(fp_serialize_state_t* state);

fp_error_t fp_serialize_varint_encode(fp_serialize_state_t* state, uint64_t value);
fp_error_t fp_serialize_varint_decode(fp_deserialize_state_t* state, uint64_t* value_out);
uint32_t fp_serialize_varint_encoded_size(uint64_t value);

fp_error_t fp_serialize_pack_fields(fp_serialize_state_t* state,
                                     const uint8_t* values, const uint8_t* widths,
                                     uint32_t count);
fp_error_t fp_serialize_unpack_fields(fp_deserialize_state_t* state,
                                       uint8_t* values, const uint8_t* widths,
                                       uint32_t count);

bool fp_serialize_layout_has_field(const fp_struct_layout_t* layout, const char* name);
fp_error_t fp_serialize_layout_version(fp_struct_layout_t* layout, uint32_t version);

void fp_serialize_state_rewind(fp_serialize_state_t* state);
void fp_deserialize_state_rewind(fp_deserialize_state_t* state);
bool fp_deserialize_state_has_more(const fp_deserialize_state_t* state);
uint32_t fp_serialize_state_remaining_capacity(const fp_serialize_state_t* state);

#ifdef __cplusplus
}
#endif

#endif
