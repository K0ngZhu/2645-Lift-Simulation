/**
 * @file    main.c
 * @brief   V3 twin-lift menu (10 December 2026).
 */
#include "scheduler.h"
#include "ui.h"

static void action_hall(System *sys, LogFile *log)
{
    int floor;
    Direction direction;
    SchedStatus status;

    if (!ui_prompt_int("Origin floor (1-13): ", FLOOR_MIN, FLOOR_MAX,
                       &floor) ||
        !ui_prompt_direction(&direction)) {
        return;
    }
    status = system_add_hall(sys, floor, direction);
    if (status == SCHED_OK) {
        ui_message("Hall call accepted: %d %s", floor,
                   lift_direction_name(direction));
        log_line(log, sys, "hall floor %d %s", floor,
                 lift_direction_name(direction));
    } else {
        ui_error("%s", sched_status_text(status));
    }
}

static void action_cabin(System *sys, LogFile *log)
{
    int lift_id;
    int floor;
    SchedStatus status;

    if (!ui_prompt_lift(&lift_id) ||
        !ui_prompt_int("Destination floor (1-13): ", FLOOR_MIN, FLOOR_MAX,
                       &floor)) {
        return;
    }
    status = system_add_cabin(sys, lift_id, floor);
    if (status == SCHED_OK) {
        ui_message("Cabin call accepted: L%d to %d", lift_id, floor);
        log_line(log, sys, "cabin L%d floor %d", lift_id, floor);
    } else {
        ui_error("%s", sched_status_text(status));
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
    system_advance(sys, seconds, &records);
    ui_served(&records);
    log_served(log, sys, &records);
}

int main(void)
{
    System sys;
    LogFile log;
    bool running = true;

    system_init(&sys, FLOOR_MIN, FLOOR_MIN);
    if (!log_open(&log, "v3_session.log")) {
        ui_error("cannot write v3_session.log; running without a log");
    }
    log_header(&log, &sys);

    while (running) {
        MenuChoice choice;

        if (!ui_prompt_menu(&choice, &sys)) {
            break;
        }
        switch (choice) {
        case MENU_EXIT:       running = false;          break;
        case MENU_HALL_CALL:  action_hall(&sys, &log);  break;
        case MENU_CABIN_CALL: action_cabin(&sys, &log); break;
        case MENU_ADVANCE:    action_advance(&sys, &log); break;
        case MENU_STATUS:     ui_status(&sys);          break;
        default:              break;
        }
    }

    log_summary(&log, &sys);
    log_close(&log);
    return 0;
}
