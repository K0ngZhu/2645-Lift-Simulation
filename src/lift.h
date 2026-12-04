/**
 * @file    lift.h
 * @brief   v1.5 single-lift controller (ELEC2645 Unit 2).
 *
 * Experimental build derived from the slim v1.0.  Fault handling has been
 * removed: normal dormitory traffic is the focus.  One tick is one
 * simulated second; the FSM in lift.c performs no I/O.
 */
#ifndef LIFT_H
#define LIFT_H

#include <stdbool.h>

#define FLOOR_MIN        1
#define FLOOR_MAX        13
#define LIFT_QUEUE_CAP   16
#define TICKS_PER_FLOOR  2
#define DOOR_OPEN_TICKS  3
#define DOOR_CLOSE_TICKS 1

typedef enum {
    LIFT_IDLE = 0,
    LIFT_MOVING_UP,
    LIFT_MOVING_DOWN,
    LIFT_DOOR_OPEN,
    LIFT_DOOR_CLOSING
} LiftState;

typedef enum { DIR_NONE = 0, DIR_UP, DIR_DOWN } LiftDirection;

typedef enum {
    LIFT_EV_NONE          = 0u,
    LIFT_EV_ARRIVED       = 1u << 0,
    LIFT_EV_DOORS_OPENED  = 1u << 1,
    LIFT_EV_DOORS_CLOSED  = 1u << 2,
    LIFT_EV_SERVED        = 1u << 3,
    LIFT_EV_TURNED        = 1u << 4
} LiftEvent;

typedef unsigned int LiftEventMask;

typedef struct {
    int           floor;
    unsigned long created_tick;
} LiftRequest;

typedef struct {
    LiftState       state;
    LiftDirection   direction;
    int             current_floor;
    int             target_floor;
    int             move_progress;
    int             door_timer;
    LiftRequest     requests[LIFT_QUEUE_CAP];
    int             request_count;
    unsigned long   clock;
    unsigned long   served_count;
    unsigned long   total_wait_ticks;
    int             last_served_floor;
    unsigned long   last_wait_ticks;
} Lift;

void        lift_init(Lift *lift, int start_floor);
LiftEventMask lift_step(Lift *lift);
bool        lift_request(Lift *lift, int floor);
int         lift_pending(const Lift *lift);
bool        lift_has_request(const Lift *lift, int floor);
const char *lift_state_name(LiftState state);
const char *lift_direction_name(LiftDirection direction);

#endif /* LIFT_H */
