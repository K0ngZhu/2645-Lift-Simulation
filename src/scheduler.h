/**
 * @file    scheduler.h
 * @brief   Twin-lift system and direction-first dispatch for V3.
 */
#ifndef SCHEDULER_H
#define SCHEDULER_H

#include "lift.h"

#define MAX_SERVED_LOG 128

typedef enum {
    SCHED_OK = 0,
    SCHED_ERR_DUP,
    SCHED_ERR_FULL,
    SCHED_ERR_FLOOR,
    SCHED_ERR_DIR,
    SCHED_ERR_LIFT,
    SCHED_ERR_NO_LIFT
} SchedStatus;

typedef struct {
    long          request_id;
    int           lift_id;
    int           floor;
    RequestType   type;
    unsigned long wait_ticks;
} ServedRecord;

typedef struct {
    ServedRecord items[MAX_SERVED_LOG];
    int          count;
    int          dropped;
} ServedLog;

typedef struct {
    Lift          lifts[NUM_LIFTS];
    unsigned long clock;
    long          next_id;
    unsigned long created;
    unsigned long served;
    unsigned long rejected;
    unsigned long total_wait;
    unsigned long worst_wait;
    unsigned long hall_calls;
    unsigned long cabin_calls;
} System;

void        system_init(System *sys, int start0, int start1);
SchedStatus system_add_hall(System *sys, int floor, Direction direction);
SchedStatus system_add_cabin(System *sys, int lift_id, int floor);
int         system_pick_lift(const System *sys, int floor, Direction direction);
void        system_advance(System *sys, int ticks, ServedLog *log);
const char *sched_status_text(SchedStatus status);

#endif /* SCHEDULER_H */
