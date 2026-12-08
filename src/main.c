/**
 * @file    main.c
 * @brief   V2 single-lift menu, session state and experiment wiring.
 *
 * Date: 6 December 2026.  Hall calls with direction are added on top of
 * the V1.5 destination model; the second lift and scheduler are V3.
 */
#include "system.h"
#include "ui.h"

static void session_init(System *sys)
{
    sys->clock = 0;
    sys->next_id = 1;
    sys->created = 0;
    sys->served = 0;
    sys->rejected = 0;
    sys->hall_calls = 0;
    sys->cabin_calls = 0;
    sys->total_wait = 0;
    sys->worst_wait = 0;
    lift_init(&sys->lift, FLOOR_MIN);
}

static bool add_hall(System *sys, int floor, Direction direction)
{
    Request request;

    if ((direction == DIR_UP && floor == FLOOR_MAX) ||
        (direction == DIR_DOWN && floor == FLOOR_MIN)) {
        ui_error("call cannot be served at this floor");
        return false;
    }
    if (lift_has_hall(&sys->lift, floor,
                      direction == DIR_UP ? REQ_HALL_UP : REQ_HALL_DOWN)) {
        ui_error("duplicate hall call");
        return false;
    }
    if (sys->lift.count >= LIFT_QUEUE_CAP) {
        ui_error("queue full");
        return false;
    }

    request.id = sys->next_id++;
    request.floor = floor;
    request.type = (direction == DIR_UP) ? REQ_HALL_UP : REQ_HALL_DOWN;
    request.direction = direction;
    request.created_tick = sys->clock;
    request.assigned_lift = 0;
    request.assigned_tick = sys->clock;
    (void)lift_enqueue(&sys->lift, &request);
    sys->created++;
    sys->hall_calls++;
    return true;
}

static bool add_cabin(System *sys, int floor)
{
    Request request;

    if (lift_has_cabin(&sys->lift, floor)) {
        ui_error("duplicate cabin call");
        return false;
    }
    if (sys->lift.count >= LIFT_QUEUE_CAP) {
        ui_error("queue full");
        return false;
    }

    request.id = sys->next_id++;
    request.floor = floor;
    request.type = REQ_CABIN;
    request.direction = DIR_NONE;
    request.created_tick = sys->clock;
    request.assigned_lift = 0;
    request.assigned_tick = sys->clock;
    (void)lift_enqueue(&sys->lift, &request);
    sys->created++;
    sys->cabin_calls++;
    return true;
}

static void session_advance(System *sys, int ticks, ServedLog *log)
{
    int tick;

    for (tick = 0; tick < ticks; tick++) {
        ServedBatch batch;
        int i;

        sys->clock++;
        batch.count = 0;
        (void)lift_step(&sys->lift, &batch);
        for (i = 0; i < batch.count; i++) {
            const Request *request = &batch.items[i];
            unsigned long wait = sys->clock - request->created_tick;

            sys->served++;
            sys->total_wait += wait;
            if (wait > sys->worst_wait) {
                sys->worst_wait = wait;
            }
            if (log != NULL && log->count < MAX_SERVED_LOG) {
                ServedRecord *record = &log->items[log->count++];

                record->request_id = request->id;
                record->floor = request->floor;
                record->type = request->type;
                record->wait_ticks = wait;
            }
        }
    }
}

static void action_hall(System *sys, LogFile *log)
{
    int floor;
    Direction direction;

    if (!ui_prompt_int("Origin floor (1-13): ", FLOOR_MIN, FLOOR_MAX,
                       &floor) ||
        !ui_prompt_direction(&direction)) {
        return;
    }
    if (add_hall(sys, floor, direction)) {
        ui_message("Hall call accepted: %d %s", floor,
                   lift_direction_name(direction));
        log_line(log, sys, "hall floor %d %s", floor,
                 lift_direction_name(direction));
    }
}

static void action_cabin(System *sys, LogFile *log)
{
    int floor;

    if (!ui_prompt_int("Destination floor (1-13): ", FLOOR_MIN, FLOOR_MAX,
                       &floor)) {
        return;
    }
    if (add_cabin(sys, floor)) {
        ui_message("Cabin call accepted: %d", floor);
        log_line(log, sys, "cabin floor %d", floor);
    }
}

static void action_advance(System *sys, LogFile *log)
{
    int seconds;
    ServedLog records;

    if (!ui_prompt_int("Seconds (1-600): ", 1, 600, &seconds)) {
        return;
    }
    records.count = 0;
    records.dropped = 0;
    session_advance(sys, seconds, &records);
    ui_served(&records);
    log_served(log, sys, &records);
}

int main(void)
{
    System sys;
    LogFile log;
    bool running = true;

    session_init(&sys);
    if (!log_open(&log, "v2_session.log")) {
        ui_error("cannot write v2_session.log; running without a log");
    }
    log_header(&log, &sys);

    while (running) {
        MenuChoice choice;

        if (!ui_prompt_menu(&choice, &sys)) {
            break;
        }
        switch (choice) {
        case MENU_EXIT:       running = false;           break;
        case MENU_HALL_CALL:  action_hall(&sys, &log);   break;
        case MENU_CABIN_CALL: action_cabin(&sys, &log);  break;
        case MENU_ADVANCE:    action_advance(&sys, &log); break;
        case MENU_STATUS:     ui_status(&sys);           break;
        default:              break;
        }
    }

    log_summary(&log, &sys);
    log_close(&log);
    return 0;
}
