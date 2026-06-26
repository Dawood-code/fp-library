#ifndef CORK_VALIDATOR_H
#define CORK_VALIDATOR_H

#include "cork/types.h"
#include "cork/message.h"
#include "cork/schema.h"
#include "cork/ast.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CORK_VALIDATOR_MAX_ERRORS 128
#define CORK_VALIDATOR_MAX_DEPTH  64

typedef enum {
    CORK_VAL_WARNING = 0,
    CORK_VAL_ERROR   = 1,
    CORK_VAL_FATAL   = 2
} cork_validator_severity;

typedef struct cork_validation_error {
    cork_validator_severity severity;
    uint32_t field_number;
    uint32_t line;
    uint32_t code;
    char message[256];
} cork_validation_error;

typedef struct cork_validation_context {
    const cork_schema *schema;
    cork_validation_error errors[CORK_VALIDATOR_MAX_ERRORS];
    uint32_t error_count;
    uint32_t max_depth;
    uint32_t current_depth;
    uint32_t fields_checked;
    uint32_t warnings;
    bool fail_fast;
} cork_validation_context;

typedef struct cork_constraint {
    uint32_t constraint_type;
    union {
        uint32_t max_length;
        uint32_t min_length;
        uint64_t max_value;
        uint64_t min_value;
        double max_float;
        double min_float;
        struct {
            uint32_t count;
            uint32_t *values;
        } enum_values;
        bool required;
    } value;
} cork_constraint;

cork_status cork_validator_init(cork_validation_context *ctx, const cork_schema *schema);
void cork_validator_reset(cork_validation_context *ctx);
cork_status cork_validator_validate_message(const cork_validation_context *ctx, const cork_message *msg);
cork_status cork_validator_validate_ast(const cork_validation_context *ctx, const cork_ast *ast);
cork_status cork_validator_check_field(const cork_validation_context *ctx, const cork_field_value *fv, const cork_field_def *def);
cork_status cork_validator_check_constraints(const cork_validation_context *ctx, const cork_field_value *fv, cork_constraint *constraints, uint32_t count);
void cork_validator_add_error(cork_validation_context *ctx, cork_validator_severity sev, uint32_t field, const char *fmt, ...);
const cork_validation_error *cork_validator_get_errors(const cork_validation_context *ctx, uint32_t *count);
bool cork_validator_has_errors(const cork_validation_context *ctx);
cork_status cork_validator_validate_schema(const cork_validation_context *ctx, const cork_schema *schema);
cork_status cork_validator_validate_packed(const cork_validation_context *ctx, const void *data, uint32_t len, uint32_t field_number);
cork_status cork_validator_check_required_fields(const cork_validation_context *ctx, const cork_message *msg, const uint32_t *required, uint32_t count);
cork_status cork_validator_validate_constraint_set(const cork_validation_context *ctx, const cork_field_value *fv, cork_constraint *constraints, uint32_t count);
const char *cork_validator_format_error(const cork_validation_error *err, char *buf, uint32_t len);
void cork_validator_clear_errors(cork_validation_context *ctx);
void cork_validator_set_max_depth(cork_validation_context *ctx, uint32_t max_depth);
uint32_t cork_validator_get_warning_count(const cork_validation_context *ctx);
uint32_t cork_validator_get_error_count(const cork_validation_context *ctx);
cork_status cork_validator_set_fail_fast(cork_validation_context *ctx, bool fail_fast);
cork_status cork_validator_validate_message_deep(const cork_validation_context *ctx, const cork_message *msg);

#ifdef __cplusplus
}
#endif

#endif



/* end of validator.h */
