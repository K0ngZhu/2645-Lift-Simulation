/**
 * @file    lift.h
 * @brief   Single-lift controller - version 1.0 (ELEC2645 Unit 2).
 *
 * The first milestone deliberately keeps the problem small:
 *   - one lift,
 *   - thirteen floors,
 *   - destination (cabin) buttons only,
 *   - a fixed request queue.
 *
 * The finite state machine lives in lift.c and never performs console or
 * file I/O.  main.c owns the menu, validation and the plain-text trace,
 * so the FSM can be compiled and unit-tested on its own.
 *
 * Time model: one tick is one simulated second.  The caller decides when
 * a tick happens; nothing in this module sleeps or reads the wall clock.
 */
#ifndef LIFT_H
#define LIFT_H

#include <stdbool.h>

/* ------------------------------------------------------------------ */
/* Configuration                                                      */
/* ------------------------------------------------------------------ */

#define FLOOR_MIN        1          /**< Lowest floor.                     */
#define FLOOR_MAX        13         /**< Highest floor.                    */
#define LIFT_QUEUE_CAP   16         /**< Destination slots (no malloc).    */

#define TICKS_PER_FLOOR  2          /**< Seconds to travel one floor.      */
#define DOOR_OPEN_TICKS  3          /**< Seconds the doors stay open.      */
#define DOOR_CLOSE_TICKS 1          /**< Seconds needed to close.          */

/* ------------------------------------------------------------------ */
/* Types                                                              */
/* ------------------------------------------------------------------ */

/** @brief Six states of the lift. */
typedef enum {
    LIFT_IDLE = 0,      /**< Standing still, doors closed.                */
    LIFT_MOVING_UP,     /**< Travelling upwards.                          */
    LIFT_MOVING_DOWN,   /**< Travelling downwards.                        */
    LIFT_DOOR_OPEN,     /**< Stopped, doors held open.                    */
    LIFT_DOOR_CLOSING,  /**< Stopped, doors closing.                      */
    LIFT_EMERGENCY      /**< Fault latched: no motion, no door movement.  */
} LiftState;

/** @brief Travel direction. */
typedef enum {
    DIR_NONE = 0,
    DIR_UP,
    DIR_DOWN
} LiftDirection;

/**
 * @brief Bits describing what happened during one lift_step().
 *
 * Several bits may be set in the same tick, for example an arrival that
 * immediately opens the doors and serves the request.
 */
typedef enum {
    LIFT_EV_NONE          = 0u,
    LIFT_EV_ARRIVED       = 1u << 0,  /**< Reached a new floor.            */
    LIFT_EV_DOORS_OPENED  = 1u << 1,  /**< Doors began to open.            */
    LIFT_EV_DOORS_CLOSED  = 1u << 2,  /**< Doors finished closing.         */
    LIFT_EV_SERVED        = 1u << 3,  /**< Request delivered.              */
    LIFT_EV_TURNED        = 1u << 4,  /**< Travel direction reversed.      */
    LIFT_EV_EMERGENCY     = 1u << 5,  /**< Fault latched.                  */
    LIFT_EV_RECOVERED     = 1u << 6   /**< Fault cleared.                  */
} LiftEvent;

/** @brief Bit mask combining one or more LiftEvent values. */
typedef unsigned int LiftEventMask;

/** @brief One destination request. */
typedef struct {
    int           floor;         /**< FLOOR_MIN..FLOOR_MAX.               */
    unsigned long created_tick;  /**< Tick at which the button was pressed*/
} LiftRequest;

/** @brief Complete state of the lift. */
typedef struct {
    LiftState     state;              /**< Current FSM state.              */
    LiftDirection direction;          /**< Current travel direction.       */
    int           current_floor;      /**< Floor at / passing.             */
    int           target_floor;       /**< Next stop, 0 when none.         */
    int           move_progress;      /**< Ticks towards the next floor.   */
    int           door_timer;         /**< Ticks left in the door phase.   */
    LiftRequest   requests[LIFT_QUEUE_CAP]; /**< Destination buttons.      */
    int           request_count;      /**< Valid entries in requests[].    */
    unsigned long clock;              /**< Simulated seconds since start.  */
    unsigned long served_count;       /**< Requests delivered.             */
    unsigned long total_wait_ticks;   /**< Sum of delivered waiting times. */
    unsigned long floors_travelled;   /**< Diagnostic: floors moved.       */
    unsigned long stops;              /**< Diagnostic: passenger stops.    */
    int           last_served_floor;  /**< Floor of the latest service.    */
    unsigned long last_wait_ticks;    /**< Wait of the latest service.     */
} Lift;

/* ------------------------------------------------------------------ */
/* Lifecycle and commands                                             */
/* ------------------------------------------------------------------ */

/** @brief Initialise a lift at @p start_floor (clamped to the shaft). */
void lift_init(Lift *lift, int start_floor);

/**
 * @brief Advance the lift by exactly one simulated second.
 *
 * @return Bit mask of LIFT_EV_* values describing the tick.
 */
LiftEventMask lift_step(Lift *lift);

/**
 * @brief Press a destination button.
 *
 * @return false for a NULL lift, an out-of-range floor, a duplicate
 *         request, a full queue or a lift in emergency.
 */
bool lift_request(Lift *lift, int floor);

/** @brief Latch a fault; the lift stops at its current floor. */
bool lift_trigger_emergency(Lift *lift);

/** @brief Clear the fault and return to IDLE. */
bool lift_resolve_emergency(Lift *lift);

/* ------------------------------------------------------------------ */
/* Queries                                                            */
/* ------------------------------------------------------------------ */

/** @brief Number of queued destinations. */
int lift_pending(const Lift *lift);

/** @brief True when @p floor is already queued. */
bool lift_has_request(const Lift *lift, int floor);

/** @brief "IDLE" / "MOVING UP" / ... / "EMERGENCY". */
const char *lift_state_name(LiftState state);

/** @brief "NONE" / "UP" / "DOWN". */
const char *lift_direction_name(LiftDirection direction);

#endif /* LIFT_H */
