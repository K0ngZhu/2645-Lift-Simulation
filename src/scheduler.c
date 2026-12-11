/**
 * @file    scheduler.c
 * @brief   Two lifts, hall/cabin calls and direction-first assignment.
 */
#include "scheduler.h"

#include <stddef.h>

/** Direction classes; a class gap dominates any distance. */
enum {
    CLASS_ALIGNED = 0,
    CLASS_DETOUR = 1,
    CLASS_OPPOSING = 2
};

static int distance(int a, int b)
{
    int d = a - b;
    return d < 0 ? -d : d;
}

/**
 * @brief Classify a car for a hall call.
 *
 * ALIGNED: idle on the correct side, or moving the call's way and not yet
 *          past the floor.
 * DETOUR : idle on the wrong side, or moving the call's way but already
 *          past it.
 * OPPOSING: moving the other way.
 */
static int direction_class(const Lift *lift, int floor, Direction direction)
{
    bool ahead = (direction == DIR_UP) ? floor >= lift->current_floor
                                       : floor <= lift->current_floor;

    if (lift->state == LIFT_IDLE || lift->direction == DIR_NONE) {
        return ahead ? CLASS_ALIGNED : CLASS_DETOUR;
    }
    if (lift->direction == direction) {
        return ahead ? CLASS_ALIGNED : CLASS_DETOUR;
    }
    return CLASS_OPPOSING;
}

void system_init(System *sys, int start0, int start1)
{
    if (sys == NULL) {
        return;
    }
    if (start0 < FLOOR_MIN || start0 > FLOOR_MAX) {
        start0 = FLOOR_MIN;
    }
    if (start1 < FLOOR_MIN || start1 > FLOOR_MAX) {
        start1 = FLOOR_MIN;
    }
    sys->clock = 0;
    sys->next_id = 1;
    sys->created = 0;
    sys->served = 0;
    sys->rejected = 0;
    sys->total_wait = 0;
    sys->worst_wait = 0;
    sys->hall_calls = 0;
    sys->cabin_calls = 0;
    lift_init(&sys->lifts[0], 0, start0);
    lift_init(&sys->lifts[1], 1, start1);
}

/**
 * @brief Direction-first choice: class dominates, then distance and load.
 *
 * @return Lift index, or -1 when both queues are full.
 */
int system_pick_lift(const System *sys, int floor, Direction direction)
{
    int best = -1;
    long best_score = 0;
    int i;

    for (i = 0; i < NUM_LIFTS; i++) {
        const Lift *lift = &sys->lifts[i];
        long score;

        if (lift->count >= LIFT_QUEUE_CAP) {
            continue;
        }
        score = (long)direction_class(lift, floor, direction) * 1000L +
                (long)distance(floor, lift->current_floor) * 10L +
                (long)lift->count;
        if (best < 0 || score < best_score) {
            best = i;
            best_score = score;
        }
    }
    return best;
}

SchedStatus system_add_hall(System *sys, int floor, Direction direction)
{
    Request request;
    int lift_id;
    int i;

    if (sys == NULL) {
        return SCHED_ERR_FLOOR;
    }
    if (floor < FLOOR_MIN || floor > FLOOR_MAX) {
        return SCHED_ERR_FLOOR;
    }
    if (direction != DIR_UP && direction != DIR_DOWN) {
        return SCHED_ERR_DIR;
    }
    if ((direction == DIR_UP && floor == FLOOR_MAX) ||
        (direction == DIR_DOWN && floor == FLOOR_MIN)) {
        return SCHED_ERR_DIR;
    }

    for (i = 0; i < NUM_LIFTS; i++) {
        if (lift_has_hall(&sys->lifts[i], floor,
                          direction == DIR_UP ? REQ_HALL_UP
                                              : REQ_HALL_DOWN)) {
            return SCHED_ERR_DUP;
        }
    }

    lift_id = system_pick_lift(sys, floor, direction);
    if (lift_id < 0) {
        sys->rejected++;
        return SCHED_ERR_NO_LIFT;
    }

    request.id = sys->next_id++;
    request.floor = floor;
    request.type = (direction == DIR_UP) ? REQ_HALL_UP : REQ_HALL_DOWN;
    request.direction = direction;
    request.created_tick = sys->clock;
    request.assigned_lift = lift_id;
    request.assigned_tick = sys->clock;

    if (!lift_enqueue(&sys->lifts[lift_id], &request)) {
        sys->rejected++;
        return SCHED_ERR_FULL;
    }
    sys->created++;
    sys->hall_calls++;
    return SCHED_OK;
}

SchedStatus system_add_cabin(System *sys, int lift_id, int floor)
{
    Request request;

    if (sys == NULL) {
        return SCHED_ERR_LIFT;
    }
    if (lift_id < 0 || lift_id >= NUM_LIFTS) {
        return SCHED_ERR_LIFT;
    }
    if (floor < FLOOR_MIN || floor > FLOOR_MAX) {
        return SCHED_ERR_FLOOR;
    }
    if (lift_has_cabin(&sys->lifts[lift_id], floor)) {
        return SCHED_ERR_DUP;
    }

    request.id = sys->next_id++;
    request.floor = floor;
    request.type = REQ_CABIN;
    request.direction = DIR_NONE;
    request.created_tick = sys->clock;
    request.assigned_lift = lift_id;
    request.assigned_tick = sys->clock;

    if (!lift_enqueue(&sys->lifts[lift_id], &request)) {
        sys->rejected++;
        return SCHED_ERR_FULL;
    }
    sys->created++;
    sys->cabin_calls++;
    return SCHED_OK;
}

void system_advance(System *sys, int ticks, ServedLog *log)
{
    int tick;

    if (sys == NULL || ticks <= 0) {
        return;
    }
    for (tick = 0; tick < ticks; tick++) {
        int i;

        sys->clock++;
        for (i = 0; i < NUM_LIFTS; i++) {
            ServedBatch batch;
            int j;

            batch.count = 0;
            (void)lift_step(&sys->lifts[i], &batch);
            for (j = 0; j < batch.count; j++) {
                const Request *request = &batch.items[j];
                unsigned long wait = sys->clock - request->created_tick;

                sys->served++;
                sys->total_wait += wait;
                if (wait > sys->worst_wait) {
                    sys->worst_wait = wait;
                }
                if (log != NULL) {
                    if (log->count < MAX_SERVED_LOG) {
                        ServedRecord *record = &log->items[log->count++];

                        record->request_id = request->id;
                        record->lift_id = i;
                        record->floor = request->floor;
                        record->type = request->type;
                        record->wait_ticks = wait;
                    } else {
                        log->dropped++;
                    }
                }
            }
        }
    }
}

const char *sched_status_text(SchedStatus status)
{
    switch (status) {
    case SCHED_OK:        return "accepted";
    case SCHED_ERR_DUP:   return "duplicate call";
    case SCHED_ERR_FULL:  return "queue full";
    case SCHED_ERR_FLOOR: return "floor out of range";
    case SCHED_ERR_DIR:   return "invalid direction or floor";
    case SCHED_ERR_LIFT:  return "unknown lift";
    case SCHED_ERR_NO_LIFT: return "no lift available";
    default:              return "unknown status";
    }
}
