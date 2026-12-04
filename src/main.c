/**
 * @file    main.c
 * @brief   v1.5 menu and text trace (fault handling removed).
 *
 * The console layer validates input, advances the FSM tick by tick and
 * mirrors events to v1_5_session.log.  All lift behaviour is in lift.c.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lift.h"

static FILE *log_file;

static void log_line(const char *format, ...)
{
    va_list args;

    if (log_file == NULL) {
        return;
    }
    va_start(args, format);
    vfprintf(log_file, format, args);
    va_end(args);
    fputc('\n', log_file);
}

static void log_open(void)
{
    log_file = fopen("v1_5_session.log", "w");
    if (log_file == NULL) {
        puts("Warning: cannot write v1_5_session.log; running without a log.");
        return;
    }
    fprintf(log_file, "v1.5 single lift: %d floors, %d s/floor, "
                      "queue %d\n", FLOOR_MAX, TICKS_PER_FLOOR,
            LIFT_QUEUE_CAP);
}

static void log_close(const Lift *lift)
{
    if (log_file == NULL) {
        return;
    }
    fprintf(log_file, "[%06lu] end: served=%lu avg=%.1f s\n", lift->clock,
            lift->served_count,
            lift->served_count ? (double)lift->total_wait_ticks /
                                 (double)lift->served_count : 0.0);
    fclose(log_file);
    log_file = NULL;
}

static double average_wait(const Lift *lift)
{
    return lift->served_count ? (double)lift->total_wait_ticks /
                                (double)lift->served_count : 0.0;
}

static bool read_line(const char *prompt, char *buffer, size_t size)
{
    size_t length;

    if (prompt != NULL) {
        fputs(prompt, stdout);
        fflush(stdout);
    }
    if (fgets(buffer, (int)size, stdin) == NULL) {
        return false;
    }
    if (strchr(buffer, '\n') == NULL) {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {
        }
    }
    length = strlen(buffer);
    while (length > 0 && (buffer[length - 1] == '\n' ||
                          buffer[length - 1] == '\r')) {
        buffer[--length] = '\0';
    }
    return true;
}

static bool read_int(const char *prompt, int min_value, int max_value,
                     int *value)
{
    char line[128];

    for (;;) {
        char *end;
        long parsed;

        if (!read_line(prompt, line, sizeof(line))) {
            return false;
        }
        parsed = strtol(line, &end, 10);
        if (end == line || *end != '\0' ||
            parsed < (long)min_value || parsed > (long)max_value) {
            printf("  Enter %d..%d.\n", min_value, max_value);
            continue;
        }
        *value = (int)parsed;
        return true;
    }
}

static void show_status(const Lift *lift)
{
    int i;

    printf("\nt=%lu s  %s  floor %d  target %d  queue %d\n", lift->clock,
           lift_state_name(lift->state), lift->current_floor,
           lift->target_floor, lift->request_count);
    printf("served %lu  avg wait %.1f s\n", lift->served_count,
           average_wait(lift));
    printf("Queue:");
    if (lift->request_count == 0) {
        printf(" empty");
    }
    for (i = 0; i < lift->request_count; i++) {
        printf(" %d", lift->requests[i].floor);
    }
    putchar('\n');
}

static void show_menu(const Lift *lift)
{
    printf("\n[%lu s] %s  floor %d  queue %d\n", lift->clock,
           lift_state_name(lift->state), lift->current_floor,
           lift->request_count);
    puts("1 request  2 advance  3 status  0 exit");
}

static void show_events(const Lift *lift, LiftEventMask events)
{
    if (events & LIFT_EV_ARRIVED) {
        printf("  t=%lu  arrived at %d\n", lift->clock, lift->current_floor);
        log_line("[%06lu] arrived %d", lift->clock, lift->current_floor);
    }
    if (events & LIFT_EV_DOORS_OPENED) {
        printf("  t=%lu  doors opening\n", lift->clock);
        log_line("[%06lu] doors opening", lift->clock);
    }
    if (events & LIFT_EV_SERVED) {
        printf("  t=%lu  served %d after %lu s\n", lift->clock,
               lift->last_served_floor, lift->last_wait_ticks);
        log_line("[%06lu] served %d wait=%lu", lift->clock,
                 lift->last_served_floor, lift->last_wait_ticks);
    }
    if (events & LIFT_EV_DOORS_CLOSED) {
        printf("  t=%lu  doors closed\n", lift->clock);
        log_line("[%06lu] doors closed", lift->clock);
    }
    if (events & LIFT_EV_TURNED) {
        printf("  t=%lu  direction %s\n", lift->clock,
               lift_direction_name(lift->direction));
        log_line("[%06lu] direction %s", lift->clock,
                 lift_direction_name(lift->direction));
    }
}

static void do_request(Lift *lift)
{
    int floor;

    if (!read_int("Floor (1-13): ", FLOOR_MIN, FLOOR_MAX, &floor)) {
        return;
    }
    if (lift_has_request(lift, floor)) {
        printf("Floor %d already requested.\n", floor);
    } else if (lift_pending(lift) >= LIFT_QUEUE_CAP) {
        puts("Queue full.");
    } else if (lift_request(lift, floor)) {
        printf("Request floor %d at t=%lu s.\n", floor, lift->clock);
        log_line("[%06lu] request %d", lift->clock, floor);
    }
}

static void do_advance(Lift *lift)
{
    int seconds;
    int i;

    if (!read_int("Seconds (1-600): ", 1, 600, &seconds)) {
        return;
    }
    for (i = 0; i < seconds; i++) {
        show_events(lift, lift_step(lift));
    }
    printf("t=%lu s  %s  floor %d\n", lift->clock,
           lift_state_name(lift->state), lift->current_floor);
    log_line("[%06lu] advanced %d s to floor %d", lift->clock, seconds,
             lift->current_floor);
}

int main(void)
{
    Lift lift;
    bool running = true;

    lift_init(&lift, FLOOR_MIN);
    log_open();
    puts("ELEC2645 Unit 2 - single lift v1.5");
    puts("13 floors | 2 s/floor | doors 3 s open, 1 s close");

    while (running) {
        int choice;

        show_menu(&lift);
        if (!read_int("Choice: ", 0, 3, &choice)) {
            break;
        }
        switch (choice) {
        case 0: running = false;       break;
        case 1: do_request(&lift);     break;
        case 2: do_advance(&lift);     break;
        case 3: show_status(&lift);    break;
        default:                       break;
        }
    }

    printf("\nSession: %lu served, average wait %.1f s.\n",
           lift.served_count, average_wait(&lift));
    log_close(&lift);
    return 0;
}
