#include "fp_state.h"
#include "fp_log.h"
#include <stdlib.h>
#include <string.h>

fp_error_t fp_state_machine_init(fp_state_machine_t* fsm, fp_state_def_t* states,
                                  uint32_t state_count, fp_state_id_t initial)
{
    if (!fsm || !states || state_count == 0)
        return FP_ERR_INVALID_PARAM;

    memset(fsm, 0, sizeof(fp_state_machine_t));
    fsm->states = states;
    fsm->state_count = state_count;
    fsm->current_state = initial;
    fsm->previous_state = initial;
    fsm->active = true;

    if (initial < state_count && states[initial].entry_handler) {
        states[initial].entry_handler(fsm, NULL, initial);
    }

    return FP_OK;
}

void fp_state_machine_reset(fp_state_machine_t* fsm, fp_state_id_t state)
{
    if (!fsm)
        return;

    if (fsm->current_state < fsm->state_count &&
        fsm->states[fsm->current_state].exit_handler) {
        fsm->states[fsm->current_state].exit_handler(
            fsm, NULL, fsm->current_state);
    }

    fsm->previous_state = fsm->current_state;
    fsm->current_state = state;
    fsm->error_state = false;
    fsm->active = true;
    fsm->transition_depth = 0;
    fsm->history_count = 0;

    if (state < fsm->state_count && fsm->states[state].entry_handler) {
        fsm->states[state].entry_handler(fsm, NULL, state);
    }
}

fp_error_t fp_state_machine_add_transition(fp_state_machine_t* fsm,
                                            fp_state_id_t source, fp_event_id_t event,
                                            fp_state_id_t target, uint32_t priority)
{
    if (!fsm || fsm->transition_count >= FP_STATE_MAX_TRANSITIONS)
        return FP_ERR_INVALID_PARAM;

    fp_state_transition_t* t = &fsm->transitions[fsm->transition_count++];
    t->source = source;
    t->event = event;
    t->target = target;
    t->priority = priority;
    t->internal = (source == target);

    return FP_OK;
}

fp_error_t fp_state_machine_add_guard(fp_state_machine_t* fsm,
                                       fp_state_id_t source, fp_event_id_t event,
                                       fp_guard_fn_t guard)
{
    if (!fsm || !guard)
        return FP_ERR_INVALID_PARAM;

    for (uint32_t i = 0; i < fsm->transition_count; i++) {
        fp_state_transition_t* t = &fsm->transitions[i];
        if (t->source == source && t->event == event) {
            if (t->guard_count < FP_STATE_MAX_GUARDS) {
                t->guards[t->guard_count++] = guard;
                return FP_OK;
            }
            return FP_ERR_SESSION_LIMIT;
        }
    }

    return FP_ERR_NOT_FOUND;
}

fp_error_t fp_state_machine_add_action(fp_state_machine_t* fsm,
                                        fp_state_id_t source, fp_event_id_t event,
                                        fp_action_fn_t action)
{
    if (!fsm || !action)
        return FP_ERR_INVALID_PARAM;

    for (uint32_t i = 0; i < fsm->transition_count; i++) {
        fp_state_transition_t* t = &fsm->transitions[i];
        if (t->source == source && t->event == event) {
            if (t->action_count < FP_STATE_MAX_HANDLERS) {
                t->actions[t->action_count++] = action;
                return FP_OK;
            }
            return FP_ERR_SESSION_LIMIT;
        }
    }

    return FP_ERR_NOT_FOUND;
}

static fp_state_transition_t* find_transition(fp_state_machine_t* fsm,
                                                fp_state_id_t source, fp_event_id_t event)
{
    fp_state_transition_t* best = NULL;

    for (uint32_t i = 0; i < fsm->transition_count; i++) {
        fp_state_transition_t* t = &fsm->transitions[i];
        if (t->source == source && t->event == event) {
            if (!best || t->priority < best->priority) {
                best = t;
            }
        }
    }

    if (!best) {
        for (uint32_t i = 0; i < fsm->transition_count; i++) {
            fp_state_transition_t* t = &fsm->transitions[i];
            if (t->source == FP_STATE_MAX_STATES && t->event == event) {
                if (!best || t->priority < best->priority) {
                    best = t;
                }
            }
        }
    }

    return best;
}

fp_error_t fp_state_machine_dispatch(fp_state_machine_t* fsm, void* context,
                                      fp_event_id_t event, const void* event_data)
{
    if (!fsm || !fsm->active)
        return FP_ERR_INVALID_PARAM;

    if (fsm->transition_depth > 16) {
        fp_log_write_fmt(FP_LOG_LEVEL_ERROR, "State machine recursion limit reached");
        return FP_ERR_INTERNAL;
    }

    fp_state_id_t current = fsm->current_state;
    fp_state_transition_t* trans = find_transition(fsm, current, event);

    if (!trans) {
        if (fsm->history_count < 16) {
            fsm->event_history[fsm->history_count++] = event;
        }
        return FP_ERR_NOT_FOUND;
    }

    for (uint32_t i = 0; i < trans->guard_count; i++) {
        fp_guard_result_t guard_result = trans->guards[i](fsm, context, event, event_data);
        if (guard_result == FP_GUARD_DENY) {
            return FP_ERR_INVALID_STATE;
        }
        if (guard_result == FP_GUARD_DEFER) {
            if (fsm->history_count < 16) {
                fsm->event_history[fsm->history_count++] = event;
            }
            return FP_OK;
        }
    }

    fsm->transition_depth++;

    if (!trans->internal) {
        if (current < fsm->state_count && fsm->states[current].exit_handler) {
            fsm->states[current].exit_handler(fsm, context, current);
        }
    }

    fp_error_t action_err = FP_OK;
    for (uint32_t i = 0; i < trans->action_count; i++) {
        action_err = trans->actions[i](fsm, context, event, event_data);
        if (action_err != FP_OK) {
            break;
        }
    }

    if (!trans->internal) {
        fsm->previous_state = current;
        fsm->current_state = trans->target;

        if (trans->target < fsm->state_count && fsm->states[trans->target].entry_handler) {
            fp_error_t entry_err = fsm->states[trans->target].entry_handler(
                fsm, context, trans->target);
            if (entry_err != FP_OK) {
                fsm->error_state = true;
                fsm->transition_depth--;
                return entry_err;
            }
        }

        if (trans->target < fsm->state_count && fsm->states[trans->target].is_final) {
            fsm->active = false;
        }
    }

    fsm->transition_depth--;

    if (fsm->history_count < 16) {
        fsm->event_history[fsm->history_count++] = event;
    }

    return action_err;
}

fp_state_id_t fp_state_machine_current(const fp_state_machine_t* fsm)
{
    if (!fsm)
        return 0;
    return fsm->current_state;
}

bool fp_state_machine_is_active(const fp_state_machine_t* fsm)
{
    return fsm && fsm->active;
}

bool fp_state_machine_in_state(const fp_state_machine_t* fsm, fp_state_id_t state)
{
    return fsm && fsm->current_state == state;
}

const char* fp_state_machine_state_name(const fp_state_machine_t* fsm)
{
    if (!fsm || fsm->current_state >= fsm->state_count)
        return "UNKNOWN";
    return fsm->states[fsm->current_state].name;
}

fp_error_t fp_state_machine_defer_event(fp_state_machine_t* fsm, fp_event_id_t event,
                                         const void* event_data)
{
    if (!fsm)
        return FP_ERR_INVALID_PARAM;

    (void)event_data;

    if (fsm->history_count < 16) {
        fsm->event_history[fsm->history_count++] = event;
    }

    return FP_OK;
}

void fp_state_machine_process_deferred(fp_state_machine_t* fsm, void* context)
{
    if (!fsm)
        return;

    uint32_t count = fsm->history_count;
    fsm->history_count = 0;

    for (uint32_t i = 0; i < count && fsm->active; i++) {
        fp_state_machine_dispatch(fsm, context, fsm->event_history[i], NULL);
    }
}
