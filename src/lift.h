/**
 * @file    lift.h
 * @brief   Single-lift FSM for the V3 twin-lift project (10 December 2026).
 *
 * V3 adds a second car and direction-first dispatch on top of V2's
 * single-lift hall-call model.  The same Lift type is used twice; the
 * scheduler decides which car takes a hall call.  No fault state is
 * modelled in V3.
 */
#ifndef LIFT_H
#define LIFT_H

#include <stdbool.h>

#define NUM_LIFTS        2
#define FLOOR_MIN        1
#define FLOOR_MAX        13
#define LIFT_QUEUE_CAP   32
#define TICKS_PER_FLOOR  2
#define DOOR_OPEN_TICKS  3
#define DOOR_CLOSE_TICKS 1

typedef enum { DIR_NONE = 0, DIR_UP, DIR_DOWN } Direction;

typedef enum {
    LIFT_IDLE = 0,
    LIFT_MOVING_UP,
    LIFT_MOVING_DOWN,
    LIFT_DOOR_OPEN,
    LIFT_DOOR_CLOSING
} LiftState;

typedef enum { REQ_HALL_UP = 0, REQ_HALL_DOWN, REQ_CABIN } RequestType;

/** A hall request carries a direction; a cabin request does not. */
typedef struct {
    long          id;
    int           floor;          /**< origin for hall, destination for cabin */
    RequestType   type;
    Direction     direction;
    unsigned long created_tick;
    int           assigned_lift;
    unsigned long assigned_tick;
} Request;

typedef struct {
    Request items[LIFT_QUEUE_CAP];
    int     count;
} ServedBatch;

typedef struct {
    int           id;
    LiftState     state;
    Direction     direction;
    int           current_floor;
    int           target_floor;
    int           move_progress;
    int           door_timer;
    Request       queue[LIFT_QUEUE_CAP];
    int           count;
} Lift;

typedef enum {
    LIFT_EV_NONE          = 0u,
    LIFT_EV_ARRIVED       = 1u << 0,
    LIFT_EV_DOORS_OPENED  = 1u << 1,
    LIFT_EV_DOORS_CLOSED  = 1u << 2,
    LIFT_EV_SERVED        = 1u << 3,
    LIFT_EV_TURNED        = 1u << 4
} LiftEvent;

typedef unsigned int LiftEventMask;

void        lift_init(Lift *lift, int id, int start_floor);
LiftEventMask lift_step(Lift *lift, ServedBatch *served);
bool        lift_enqueue(Lift *lift, const Request *request);
int         lift_pending(const Lift *lift);
bool        lift_has_hall(const Lift *lift, int floor, RequestType type);
bool        lift_has_cabin(const Lift *lift, int floor);
const char *lift_state_name(LiftState state);
const char *lift_direction_name(Direction direction);
const char *request_type_name(RequestType type);

#endif /* LIFT_H */
