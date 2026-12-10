/**
 * @file    lift.c
 * @brief   Five-state FSM for one lift in V3 (no fault path).
 */
#include "lift.h"

#include <stddef.h>

static bool work_ahead(const Lift *lift, int sign)
{
    int i;

    for (i = 0; i < lift->count; i++) {
        int delta = lift->queue[i].floor - lift->current_floor;

        if (delta * sign > 0) {
            return true;
        }
    }
    return false;
}

static bool request_matches(const Lift *lift, const Request *request)
{
    if (request->floor != lift->current_floor) {
        return false;
    }
    if (request->type == REQ_CABIN) {
        return true;
    }
    if (lift->direction == DIR_UP) {
        return request->type == REQ_HALL_UP || !work_ahead(lift, 1);
    }
    if (lift->direction == DIR_DOWN) {
        return request->type == REQ_HALL_DOWN || !work_ahead(lift, -1);
    }
    return true; /* idle: accept either direction at this floor */
}

static bool has_request_here(const Lift *lift)
{
    int i;

    for (i = 0; i < lift->count; i++) {
        if (lift->queue[i].floor == lift->current_floor) {
            return true;
        }
    }
    return false;
}

static bool has_servable_here(const Lift *lift)
{
    int i;

    for (i = 0; i < lift->count; i++) {
        if (request_matches(lift, &lift->queue[i])) {
            return true;
        }
    }
    return false;
}

static int serve_here(Lift *lift, ServedBatch *served)
{
    int n = 0;
    int i = 0;

    while (i < lift->count) {
        if (request_matches(lift, &lift->queue[i])) {
            if (served->count < LIFT_QUEUE_CAP) {
                served->items[served->count++] = lift->queue[i];
            }
            {
                int j;
                for (j = i; j < lift->count - 1; j++) {
                    lift->queue[j] = lift->queue[j + 1];
                }
            }
            lift->count--;
            n++;
        } else {
            i++;
        }
    }
    return n;
}

static LiftEventMask open_doors(Lift *lift, ServedBatch *served)
{
    LiftEventMask events = LIFT_EV_DOORS_OPENED;

    lift->state = LIFT_DOOR_OPEN;
    lift->door_timer = DOOR_OPEN_TICKS;
    lift->move_progress = 0;
    if (serve_here(lift, served) > 0) {
        events |= LIFT_EV_SERVED;
    }
    return events;
}

static LiftEventMask start_moving(Lift *lift)
{
    bool up = work_ahead(lift, 1);
    bool down = work_ahead(lift, -1);
    Direction desired = lift->direction;
    bool turned;
    int i;
    int best = 0;

    if (!up && !down) {
        lift->state = LIFT_IDLE;
        lift->direction = DIR_NONE;
        lift->target_floor = 0;
        lift->move_progress = 0;
        return LIFT_EV_NONE;
    }
    if (desired == DIR_UP && !up) {
        desired = DIR_DOWN;
    } else if (desired == DIR_DOWN && !down) {
        desired = DIR_UP;
    } else if (desired == DIR_NONE) {
        desired = up ? DIR_UP : DIR_DOWN;
    }
    turned = lift->direction != DIR_NONE && lift->direction != desired;
    lift->direction = desired;

    for (i = 0; i < lift->count; i++) {
        int floor = lift->queue[i].floor;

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
    lift->state = (desired == DIR_UP) ? LIFT_MOVING_UP : LIFT_MOVING_DOWN;
    lift->move_progress = 0;
    return turned ? LIFT_EV_TURNED : LIFT_EV_NONE;
}

static LiftEventMask step_idle(Lift *lift, ServedBatch *served)
{
    int i;

    if (lift->count == 0) {
        lift->direction = DIR_NONE;
        lift->target_floor = 0;
        return LIFT_EV_NONE;
    }
    if (has_request_here(lift)) {
        if (lift->direction == DIR_NONE) {
            for (i = 0; i < lift->count; i++) {
                if (lift->queue[i].floor == lift->current_floor &&
                    lift->queue[i].type != REQ_CABIN) {
                    lift->direction = lift->queue[i].direction;
                    break;
                }
            }
        }
        if (has_servable_here(lift)) {
            return open_doors(lift, served);
        }
    }
    return start_moving(lift);
}

static LiftEventMask step_moving(Lift *lift, ServedBatch *served)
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

    if (has_servable_here(lift)) {
        return events | open_doors(lift, served);
    }
    if ((delta > 0 && lift->current_floor >= FLOOR_MAX) ||
        (delta < 0 && lift->current_floor <= FLOOR_MIN)) {
        events |= start_moving(lift);
    }
    return events;
}

static LiftEventMask step_open(Lift *lift)
{
    if (--lift->door_timer <= 0) {
        lift->state = LIFT_DOOR_CLOSING;
        lift->door_timer = DOOR_CLOSE_TICKS;
    }
    return LIFT_EV_NONE;
}

static LiftEventMask step_close(Lift *lift, ServedBatch *served)
{
    LiftEventMask events = LIFT_EV_DOORS_CLOSED;

    if (--lift->door_timer > 0) {
        return LIFT_EV_NONE;
    }
    if (lift->count == 0) {
        lift->state = LIFT_IDLE;
        lift->direction = DIR_NONE;
        lift->target_floor = 0;
        lift->move_progress = 0;
        return events;
    }
    if (has_servable_here(lift)) {
        return events | open_doors(lift, served);
    }
    return events | start_moving(lift);
}

void lift_init(Lift *lift, int id, int start_floor)
{
    if (lift == NULL) {
        return;
    }
    lift->id = id;
    lift->state = LIFT_IDLE;
    lift->direction = DIR_NONE;
    lift->current_floor = start_floor < FLOOR_MIN ? FLOOR_MIN
                        : start_floor > FLOOR_MAX ? FLOOR_MAX
                        : start_floor;
    lift->target_floor = 0;
    lift->move_progress = 0;
    lift->door_timer = 0;
    lift->count = 0;
}

LiftEventMask lift_step(Lift *lift, ServedBatch *served)
{
    if (lift == NULL || served == NULL) {
        return LIFT_EV_NONE;
    }
    switch (lift->state) {
    case LIFT_IDLE:         return step_idle(lift, served);
    case LIFT_MOVING_UP:
    case LIFT_MOVING_DOWN:  return step_moving(lift, served);
    case LIFT_DOOR_OPEN:    return step_open(lift);
    case LIFT_DOOR_CLOSING: return step_close(lift, served);
    default:                return LIFT_EV_NONE;
    }
}

bool lift_enqueue(Lift *lift, const Request *request)
{
    if (lift == NULL || request == NULL || lift->count >= LIFT_QUEUE_CAP) {
        return false;
    }
    lift->queue[lift->count++] = *request;
    return true;
}

int lift_pending(const Lift *lift)
{
    return (lift == NULL) ? 0 : lift->count;
}

bool lift_has_hall(const Lift *lift, int floor, RequestType type)
{
    int i;

    for (i = 0; lift != NULL && i < lift->count; i++) {
        if (lift->queue[i].floor == floor && lift->queue[i].type == type) {
            return true;
        }
    }
    return false;
}

bool lift_has_cabin(const Lift *lift, int floor)
{
    int i;

    for (i = 0; lift != NULL && i < lift->count; i++) {
        if (lift->queue[i].floor == floor &&
            lift->queue[i].type == REQ_CABIN) {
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

const char *lift_direction_name(Direction direction)
{
    static const char *names[] = { "NONE", "UP", "DOWN" };
    return (direction >= DIR_NONE && direction <= DIR_DOWN)
               ? names[direction] : "UNKNOWN";
}

const char *request_type_name(RequestType type)
{
    switch (type) {
    case REQ_HALL_UP:   return "UP";
    case REQ_HALL_DOWN: return "DOWN";
    case REQ_CABIN:     return "CABIN";
    default:            return "?";
    }
}
