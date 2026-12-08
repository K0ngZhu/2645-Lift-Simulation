/**
 * @file    system.h
 * @brief   Single-lift session state for V2.
 */
#ifndef SYSTEM_H
#define SYSTEM_H

#include "lift.h"

#define MAX_SERVED_LOG 128

typedef struct {
    long          request_id;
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
    Lift          lift;
    unsigned long clock;
    long          next_id;
    unsigned long created;
    unsigned long served;
    unsigned long rejected;
    unsigned long hall_calls;
    unsigned long cabin_calls;
    unsigned long total_wait;
    unsigned long worst_wait;
} System;

#endif /* SYSTEM_H */
