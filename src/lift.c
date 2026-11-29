/**
 * @file    lift.c
 * @brief   Six-state finite-state machine for the v1.0 single lift.
 *
 * ELEC2645 Embedded Systems Project - Unit 2 (Individual Project)
 * Development version 1.0, 23 November 2026.
 *
 * Design notes
 * ------------
 * - One call to lift_step() advances the simulation by one second.
 * - Requests are destination buttons only; there are no hall calls yet.
 * - The car keeps its direction while work remains ahead and reverses at
 *   the end of a sweep, producing simple LOOK/SCAN behaviour.
 * - No printf, scanf, malloc or global state appears in this file, which
 *   is what allows tests/test_lift.c to link the FSM directly.
 */
#include "lift.h"

#include <stddef.h>

/* ------------------------------------------------------------------ */
/* Internal helpers                                                   */
/* ------------------------------------------------------------------ */

static int clamp_floor(int floor)
{
    if (floor < FLOOR_MIN) {
        return FLOOR_MIN;
    }
    if (floor > FLOOR_MAX) {
        return FLOOR_MAX;
    }
    return floor;
}

static bool has_work_above(const Lift *lift)
{
    int i;

    for (i = 0; i < lift->request_count; i++) {
        if (lift->requests[i].floor > lift->current_floor) {
            return true;
        }
    }
    return false;
}

static bool has_work_below(const Lift *lift)
{
    int i;

    for (i = 0; i < lift->request_count; i++) {
        if (lift->requests[i].floor < lift->current_floor) {
            return true;
        }
    }
    return false;
}

static bool has_request_here(const Lift *lift)
{
    int i;

    for (i = 0; i < lift->request_count; i++) {
        if (lift->requests[i].floor == lift->current_floor) {
            return true;
        }
    }
    return false;
}

static int lowest_request_above(const Lift *lift)
{
    int best = 0;
    int i;

    for (i = 0; i < lift->request_count; i++) {
        int floor = lift->requests[i].floor;

        if (floor > lift->current_floor && (best == 0 || floor < best)) {
            best = floor;
        }
    }
    return best;
}

static int highest_request_below(const Lift *lift)
{
    int best = 0;
    int i;

    for (i = 0; i < lift->request_count; i++) {
        int floor = lift->requests[i].floor;

        if (floor < lift->current_floor && floor > best) {
            best = floor;
        }
    }
    return best;
}

/**
 * @brief Pick the next direction and target, keeping the current sweep.
 *
 * @param turned  Set to true when the direction was reversed.
 * @return false when no request remains.
 */
static bool select_target(Lift *lift, bool *turned)
{
    bool above = has_work_above(lift);
    bool below = has_work_below(lift);
    LiftDirection desired = lift->direction;

    if (!above && !below) {
        return false;
    }
    if (desired == DIR_UP && !above) {
        desired = DIR_DOWN;
    } else if (desired == DIR_DOWN && !below) {
        desired = DIR_UP;
    } else if (desired == DIR_NONE) {
        desired = above ? DIR_UP : DIR_DOWN;
    }

    if (turned != NULL) {
        *turned = (lift->direction != DIR_NONE) &&
                  (lift->direction != desired);
    }
    lift->direction = desired;
    lift->target_floor = (desired == DIR_UP) ? lowest_request_above(lift)
                                             : highest_request_below(lift);
    return true;
}

/**
 * @brief Remove every request at the current floor and account for it.
 *
 * @return Number of requests served.
 */
static int serve_current_floor(Lift *lift)
{
    int served = 0;
    int i = 0;

    while (i < lift->request_count) {
        if (lift->requests[i].floor == lift->current_floor) {
            unsigned long wait = lift->clock - lift->requests[i].created_tick;
            int j;

            lift->last_served_floor = lift->current_floor;
            lift->last_wait_ticks = wait;
            lift->served_count++;
            lift->total_wait_ticks += wait;

            for (j = i; j < lift->request_count - 1; j++) {
                lift->requests[j] = lift->requests[j + 1];
            }
            lift->request_count--;
            served++;
        } else {
            i++;
        }
    }

    if (served > 0) {
        lift->stops++;
    }
    return served;
}

/** @brief Enter DOOR_OPEN and serve the current floor. */
static LiftEventMask open_doors(Lift *lift)
{
    LiftEventMask events = LIFT_EV_DOORS_OPENED;

    lift->state = LIFT_DOOR_OPEN;
    lift->door_timer = DOOR_OPEN_TICKS;
    lift->move_progress = 0;

    if (serve_current_floor(lift) > 0) {
        events |= LIFT_EV_SERVED;
    }
    return events;
}

/**
 * @brief Start travelling towards the nearest request in the chosen sweep.
 *
 * If no request remains the lift returns to IDLE instead.
 */
static LiftEventMask start_moving(Lift *lift)
{
    bool turned = false;

    if (!select_target(lift, &turned)) {
        lift->state = LIFT_IDLE;
        lift->direction = DIR_NONE;
        lift->target_floor = 0;
        lift->move_progress = 0;
        return LIFT_EV_NONE;
    }

    lift->state = (lift->direction == DIR_UP) ? LIFT_MOVING_UP
                                              : LIFT_MOVING_DOWN;
    lift->move_progress = 0;
    return turned ? LIFT_EV_TURNED : LIFT_EV_NONE;
}

/* ------------------------------------------------------------------ */
/* Per-state step functions                                           */
/* ------------------------------------------------------------------ */

static LiftEventMask step_idle(Lift *lift)
{
    if (lift->request_count == 0) {
        lift->direction = DIR_NONE;
        lift->target_floor = 0;
        return LIFT_EV_NONE;
    }
    if (has_request_here(lift)) {
        return open_doors(lift);
    }
    return start_moving(lift);
}

static LiftEventMask step_moving(Lift *lift)
{
    LiftEventMask events = LIFT_EV_NONE;
    int delta;

    lift->move_progress++;
    if (lift->move_progress < TICKS_PER_FLOOR) {
        return LIFT_EV_NONE;
    }

    /* One whole floor has been travelled. */
    lift->move_progress = 0;
    delta = (lift->state == LIFT_MOVING_UP) ? 1 : -1;
    lift->current_floor += delta;
    lift->floors_travelled++;
    events |= LIFT_EV_ARRIVED;

    if (has_request_here(lift)) {
        events |= open_doors(lift);
        return events;
    }

    /* At the top or bottom there is no further floor to move to. */
    if ((delta > 0 && lift->current_floor >= FLOOR_MAX) ||
        (delta < 0 && lift->current_floor <= FLOOR_MIN)) {
        events |= start_moving(lift);
    }
    return events;
}

static LiftEventMask step_door_open(Lift *lift)
{
    if (lift->door_timer > 0) {
        lift->door_timer--;
    }
    if (lift->door_timer == 0) {
        lift->state = LIFT_DOOR_CLOSING;
        lift->door_timer = DOOR_CLOSE_TICKS;
    }
    return LIFT_EV_NONE;
}

static LiftEventMask step_door_closing(Lift *lift)
{
    LiftEventMask events = LIFT_EV_DOORS_CLOSED;

    if (lift->door_timer > 0) {
        lift->door_timer--;
    }
    if (lift->door_timer > 0) {
        return LIFT_EV_NONE;
    }

    if (lift->request_count == 0) {
        lift->state = LIFT_IDLE;
        lift->direction = DIR_NONE;
        lift->target_floor = 0;
        lift->move_progress = 0;
        return events;
    }
    if (has_request_here(lift)) {
        events |= open_doors(lift);
        return events;
    }
    events |= start_moving(lift);
    return events;
}

/* ------------------------------------------------------------------ */
/* Public API                                                         */
/* ------------------------------------------------------------------ */

void lift_init(Lift *lift, int start_floor)
{
    if (lift == NULL) {
        return;
    }
    lift->state = LIFT_IDLE;
    lift->direction = DIR_NONE;
    lift->current_floor = clamp_floor(start_floor);
    lift->target_floor = 0;
    lift->move_progress = 0;
    lift->door_timer = 0;
    lift->request_count = 0;
    lift->clock = 0UL;
    lift->served_count = 0UL;
    lift->total_wait_ticks = 0UL;
    lift->floors_travelled = 0UL;
    lift->stops = 0UL;
    lift->last_served_floor = 0;
    lift->last_wait_ticks = 0UL;
}

LiftEventMask lift_step(Lift *lift)
{
    if (lift == NULL) {
        return LIFT_EV_NONE;
    }

    lift->clock++;

    switch (lift->state) {
    case LIFT_IDLE:
        return step_idle(lift);
    case LIFT_MOVING_UP:
    case LIFT_MOVING_DOWN:
        return step_moving(lift);
    case LIFT_DOOR_OPEN:
        return step_door_open(lift);
    case LIFT_DOOR_CLOSING:
        return step_door_closing(lift);
    case LIFT_EMERGENCY:
        return LIFT_EV_NONE;
    default:
        return LIFT_EV_NONE;
    }
}

bool lift_request(Lift *lift, int floor)
{
    int i;

    if (lift == NULL || floor < FLOOR_MIN || floor > FLOOR_MAX) {
        return false;
    }
    if (lift->state == LIFT_EMERGENCY) {
        return false;
    }
    if (lift->request_count >= LIFT_QUEUE_CAP) {
        return false;
    }
    for (i = 0; i < lift->request_count; i++) {
        if (lift->requests[i].floor == floor) {
            return false;
        }
    }

    lift->requests[lift->request_count].floor = floor;
    lift->requests[lift->request_count].created_tick = lift->clock;
    lift->request_count++;
    return true;
}

bool lift_trigger_emergency(Lift *lift)
{
    if (lift == NULL || lift->state == LIFT_EMERGENCY) {
        return false;
    }
    lift->state = LIFT_EMERGENCY;
    lift->direction = DIR_NONE;
    lift->target_floor = 0;
    lift->move_progress = 0;
    lift->door_timer = 0;
    return true;
}

bool lift_resolve_emergency(Lift *lift)
{
    if (lift == NULL || lift->state != LIFT_EMERGENCY) {
        return false;
    }
    lift->state = LIFT_IDLE;
    lift->direction = DIR_NONE;
    lift->target_floor = 0;
    lift->move_progress = 0;
    lift->door_timer = 0;
    return true;
}

int lift_pending(const Lift *lift)
{
    return (lift == NULL) ? 0 : lift->request_count;
}

bool lift_has_request(const Lift *lift, int floor)
{
    int i;

    if (lift == NULL) {
        return false;
    }
    for (i = 0; i < lift->request_count; i++) {
        if (lift->requests[i].floor == floor) {
            return true;
        }
    }
    return false;
}

const char *lift_state_name(LiftState state)
{
    switch (state) {
    case LIFT_IDLE:         return "IDLE";
    case LIFT_MOVING_UP:    return "MOVING UP";
    case LIFT_MOVING_DOWN:  return "MOVING DOWN";
    case LIFT_DOOR_OPEN:    return "DOORS OPEN";
    case LIFT_DOOR_CLOSING: return "DOORS CLOSING";
    case LIFT_EMERGENCY:    return "EMERGENCY";
    default:                return "UNKNOWN";
    }
}

const char *lift_direction_name(LiftDirection direction)
{
    switch (direction) {
    case DIR_UP:   return "UP";
    case DIR_DOWN: return "DOWN";
    case DIR_NONE:
    default:       return "NONE";
    }
}
