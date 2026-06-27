#ifndef FP_STATE_H
#define FP_STATE_H

#include "fp_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FP_STATE_MAX_TRANSITIONS 64
#define FP_STATE_MAX_STATES 32
#define FP_STATE_MAX_HANDLERS 16
#define FP_STATE_MAX_GUARDS 8

typedef uint32_t fp_state_id_t;
typedef uint32_t fp_event_id_t;

typedef enum {
    FP_GUARD_ALLOW,
    FP_GUARD_DENY,
    FP_GUARD_DEFER
} fp_guard_result_t;

typedef struct fp_state_machine_t fp_state_machine_t;

typedef fp_guard_result_t (*fp_guard_fn_t)(fp_state_machine_t* fsm, void* context,
                                            fp_event_id_t event, const void* event_data);

typedef fp_error_t (*fp_action_fn_t)(fp_state_machine_t* fsm, void* context,
                                      fp_event_id_t event, const void* event_data);

typedef fp_error_t (*fp_entry_fn_t)(fp_state_machine_t* fsm, void* context,
                                     fp_state_id_t state);

typedef fp_error_t (*fp_exit_fn_t)(fp_state_machine_t* fsm, void* context,
                                    fp_state_id_t state);

typedef struct {
    fp_state_id_t source;
    fp_event_id_t event;
    fp_state_id_t target;
    fp_guard_fn_t guards[FP_STATE_MAX_GUARDS];
    uint32_t guard_count;
    fp_action_fn_t actions[FP_STATE_MAX_HANDLERS];
    uint32_t action_count;
    fp_entry_fn_t on_entry;
    fp_exit_fn_t on_exit;
    uint32_t priority;
    bool internal;
} fp_state_transition_t;

typedef struct {
    fp_state_id_t id;
    const char* name;
    fp_entry_fn_t entry_handler;
    fp_exit_fn_t exit_handler;
    uint32_t flags;
    uint32_t timeout_ms;
    bool is_final;
    bool is_error;
} fp_state_def_t;

struct fp_state_machine_t {
    fp_state_id_t current_state;
    fp_state_id_t previous_state;
    fp_state_def_t* states;
    uint32_t state_count;
    fp_state_transition_t* transitions;
    uint32_t transition_count;
    void* user_data;
    uint32_t flags;
    uint32_t event_history[16];
    uint32_t history_count;
    bool active;
    bool error_state;
    uint32_t transition_depth;
};

fp_error_t fp_state_machine_init(fp_state_machine_t* fsm, fp_state_def_t* states,
                                  uint32_t state_count, fp_state_id_t initial);
void fp_state_machine_reset(fp_state_machine_t* fsm, fp_state_id_t state);

fp_error_t fp_state_machine_add_transition(fp_state_machine_t* fsm,
                                            fp_state_id_t source, fp_event_id_t event,
                                            fp_state_id_t target, uint32_t priority);
fp_error_t fp_state_machine_add_guard(fp_state_machine_t* fsm,
                                       fp_state_id_t source, fp_event_id_t event,
                                       fp_guard_fn_t guard);
fp_error_t fp_state_machine_add_action(fp_state_machine_t* fsm,
                                        fp_state_id_t source, fp_event_id_t event,
                                        fp_action_fn_t action);

fp_error_t fp_state_machine_dispatch(fp_state_machine_t* fsm, void* context,
                                      fp_event_id_t event, const void* event_data);
fp_state_id_t fp_state_machine_current(const fp_state_machine_t* fsm);
bool fp_state_machine_is_active(const fp_state_machine_t* fsm);
bool fp_state_machine_in_state(const fp_state_machine_t* fsm, fp_state_id_t state);

const char* fp_state_machine_state_name(const fp_state_machine_t* fsm);
fp_error_t fp_state_machine_defer_event(fp_state_machine_t* fsm, fp_event_id_t event,
                                         const void* event_data);
void fp_state_machine_process_deferred(fp_state_machine_t* fsm, void* context);

fp_error_t fp_state_machine_add_state(fp_state_machine_t* fsm, fp_state_id_t id,
                                       const char* name, fp_entry_fn_t entry,
                                       fp_exit_fn_t exit, uint32_t flags);
uint32_t fp_state_machine_count_transitions(const fp_state_machine_t* fsm,
                                             fp_state_id_t source);
uint32_t fp_state_machine_count_events(const fp_state_machine_t* fsm);

fp_error_t fp_state_machine_save_snapshot(const fp_state_machine_t* fsm,
                                           uint8_t* out, uint32_t* out_len);
fp_error_t fp_state_machine_restore_snapshot(fp_state_machine_t* fsm,
                                              const uint8_t* data, uint32_t length);

bool fp_state_machine_can_handle(const fp_state_machine_t* fsm, fp_event_id_t event);
void fp_state_machine_set_user_data(fp_state_machine_t* fsm, void* user_data);
void* fp_state_machine_get_user_data(const fp_state_machine_t* fsm);

#ifdef __cplusplus
}
#endif

#endif
