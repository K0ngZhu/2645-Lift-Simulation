/**
 * @file    lift.c
 * @brief   v1.5 five-state lift FSM (fault handling removed).
 *
 * One tick is one second.  Destination requests only; the car keeps its
 * direction while work remains ahead and reverses at the end of a sweep.
 * No printf / scanf / malloc appears here.
 */
#include "lift.h"

#include <stddef.h>

/* ---- helpers ------------------------------------------------------ */

static bool work_ahead(const Lift *lift, int sign)
{
    int i;

    for (i = 0; i < lift->request_count; i++) {
        int delta = lift->requests[i].floor - lift->current_floor;

        if (delta * sign > 0) {
            return true;
        }
    }
    return false;
}

static bool request_here(const Lift *lift)
{
    int i;

    for (i = 0; i < lift->request_count; i++) {
        if (lift->requests[i].floor == lift->current_floor) {
            return true;
        }
    }
    return false;
}

/**
 * Choose the next direction and target.  Returns false when the queue is
 * empty; sets *turned when the sweep reverses.
 */
static bool select_target(Lift *lift, bool *turned)
{
    bool up = work_ahead(lift, 1);
    bool down = work_ahead(lift, -1);
    LiftDirection desired = lift->direction;
    int best = 0;
    int i;

    if (!up && !down) {
        return false;
    }
    if (desired == DIR_UP && !up) {
        desired = DIR_DOWN;
    } else if (desired == DIR_DOWN && !down) {
        desired = DIR_UP;
    } else if (desired == DIR_NONE) {
        desired = up ? DIR_UP : DIR_DOWN;
    }

    *turned = (lift->direction != DIR_NONE) && (lift->direction != desired);
    lift->direction = desired;

    for (i = 0; i < lift->request_count; i++) {
        int floor = lift->requests[i].floor;

        if (desired == DIR_UP && floor > lift->current_floor &&
            (best == 0 || floor < best)) {
            best = floor;
        }
        if (desired == DIR_DOWN && floor < lift->current_floor &&
            floor > best) {
            best = floor;
        }
    }
    lift->target_floor = best;
    return best != 0;
}

/** Remove every request at the current floor and record its wait. */
static int serve_here(Lift *lift)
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
    return served;
}

static LiftEventMask open_doors(Lift *lift)
{
    LiftEventMask events = LIFT_EV_DOORS_OPENED;

    lift->state = LIFT_DOOR_OPEN;
    lift->door_timer = DOOR_OPEN_TICKS;
    lift->move_progress = 0;
    if (serve_here(lift) > 0) {
        events |= LIFT_EV_SERVED;
    }
    return events;
}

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

/* ---- states ------------------------------------------------------- */

static LiftEventMask step_idle(Lift *lift)
{
    if (lift->request_count == 0) {
        lift->direction = DIR_NONE;
        lift->target_floor = 0;
        return LIFT_EV_NONE;
    }
    return request_here(lift) ? open_doors(lift) : start_moving(lift);
}

static LiftEventMask step_moving(Lift *lift)
{
    LiftEventMask events = LIFT_EV_NONE;
    int delta;

    if (++lift->move_progress < TICKS_PER_FLOOR) {
        return LIFT_EV_NONE;
    }

    lift->move_progress = 0;
    delta = (lift->state == LIFT_MOVING_UP) ? 1 : -1;
    lift->current_floor += delta;
    events |= LIFT_EV_ARRIVED;

    if (request_here(lift)) {
        return events | open_doors(lift);
    }
    if ((delta > 0 && lift->current_floor >= FLOOR_MAX) ||
        (delta < 0 && lift->current_floor <= FLOOR_MIN)) {
        events |= start_moving(lift);
    }
    return events;
}

static LiftEventMask step_door_open(Lift *lift)
{
    if (--lift->door_timer <= 0) {
        lift->state = LIFT_DOOR_CLOSING;
        lift->door_timer = DOOR_CLOSE_TICKS;
    }
    return LIFT_EV_NONE;
}

static LiftEventMask step_door_closing(Lift *lift)
{
    LiftEventMask events = LIFT_EV_DOORS_CLOSED;

    if (--lift->door_timer > 0) {
        return LIFT_EV_NONE;
    }
    if (lift->request_count == 0) {
        lift->state = LIFT_IDLE;
        lift->direction = DIR_NONE;
        lift->target_floor = 0;
        lift->move_progress = 0;
        return events;
    }
    if (request_here(lift)) {
        return events | open_doors(lift);
    }
    return events | start_moving(lift);
}

/* ---- public API --------------------------------------------------- */

void lift_init(Lift *lift, int start_floor)
{
    if (lift == NULL) {
        return;
    }
    lift->state = LIFT_IDLE;
    lift->direction = DIR_NONE;
    lift->current_floor = start_floor < FLOOR_MIN ? FLOOR_MIN
                        : start_floor > FLOOR_MAX ? FLOOR_MAX
                        : start_floor;
    lift->target_floor = 0;
    lift->move_progress = 0;
    lift->door_timer = 0;
    lift->request_count = 0;
    lift->clock = 0;
    lift->served_count = 0;
    lift->total_wait_ticks = 0;
    lift->last_served_floor = 0;
    lift->last_wait_ticks = 0;
}

LiftEventMask lift_step(Lift *lift)
{
    if (lift == NULL) {
        return LIFT_EV_NONE;
    }
    lift->clock++;

    switch (lift->state) {
    case LIFT_IDLE:         return step_idle(lift);
    case LIFT_MOVING_UP:
    case LIFT_MOVING_DOWN:  return step_moving(lift);
    case LIFT_DOOR_OPEN:    return step_door_open(lift);
    case LIFT_DOOR_CLOSING: return step_door_closing(lift);
    default:                return LIFT_EV_NONE;
    }
}

bool lift_request(Lift *lift, int floor)
{
    int i;

    if (lift == NULL || floor < FLOOR_MIN || floor > FLOOR_MAX ||
        lift->request_count >= LIFT_QUEUE_CAP) {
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
    static const char *names[] = {
        "IDLE", "MOVING UP", "MOVING DOWN", "DOORS OPEN", "DOORS CLOSING"
    };
    return (state >= 0 && state <= LIFT_DOOR_CLOSING) ? names[state]
                                                      : "UNKNOWN";
}

const char *lift_direction_name(LiftDirection direction)
{
    static const char *names[] = { "NONE", "UP", "DOWN" };
    return (direction >= DIR_NONE && direction <= DIR_DOWN)
               ? names[direction] : "UNKNOWN";
}
