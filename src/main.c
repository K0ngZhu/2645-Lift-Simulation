/**
 * @file    main.c
 * @brief   Menu, input validation and text trace for the v1.0 lift.
 *
 * ELEC2645 Embedded Systems Project - Unit 2 (Individual Project)
 * Development version 1.0, 23 November 2026.
 *
 * The console layer is deliberately "dumb": it validates input, advances
 * the FSM by whole ticks, prints the events the FSM returns and mirrors
 * them to v1_session.log.  No lift behaviour is implemented here.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lift.h"

/* ------------------------------------------------------------------ */
/* Logging                                                            */
/* ------------------------------------------------------------------ */

static FILE *g_log;
static unsigned long g_log_errors;

static void log_line(const char *format, ...)
{
    va_list args;

    if (g_log == NULL) {
        return;
    }
    va_start(args, format);
    if (vfprintf(g_log, format, args) < 0) {
        g_log_errors++;
    }
    va_end(args);
    fputc('\n', g_log);
    fflush(g_log);
}

static void log_open(void)
{
    g_log = fopen("v1_session.log", "w");
    if (g_log == NULL) {
        printf("Warning: cannot write v1_session.log; "
               "the simulation will still run.\n");
        return;
    }
    fprintf(g_log, "=== ELEC2645 v1.0 single-lift session ===\n");
    fprintf(g_log, "floors=%d..%d tick=1s travel=%ds doors=%ds/%ds queue=%d\n",
            FLOOR_MIN, FLOOR_MAX, TICKS_PER_FLOOR, DOOR_OPEN_TICKS,
            DOOR_CLOSE_TICKS, LIFT_QUEUE_CAP);
    fflush(g_log);
}

static void log_close(const Lift *lift)
{
    if (g_log == NULL) {
        return;
    }
    fprintf(g_log, "[%06lu] session end: served=%lu avg_wait=%.1f s\n",
            lift->clock, lift->served_count,
            (lift->served_count > 0UL)
                ? (double)lift->total_wait_ticks / (double)lift->served_count
                : 0.0);
    fclose(g_log);
    g_log = NULL;
}

/* ------------------------------------------------------------------ */
/* Input                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief Read one line, trimming CR/LF and discarding overlong tails.
 *
 * @return false on end of input.
 */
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

    /* If the line was longer than the buffer, consume the rest so the
     * next prompt starts at a clean line boundary. */
    if (strchr(buffer, '\n') == NULL) {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {
            /* discard */
        }
    }

    length = strlen(buffer);
    while (length > 0 &&
           (buffer[length - 1] == '\n' || buffer[length - 1] == '\r')) {
        buffer[--length] = '\0';
    }
    return true;
}

/**
 * @brief Read an integer in [min_value, max_value].
 *
 * Re-prompts after empty, alphabetic or out-of-range input.  Returns
 * false only when stdin closes.
 */
static bool read_int(const char *prompt, int min_value, int max_value,
                     int *value)
{
    char line[128];

    for (;;) {
        char *end = NULL;
        long parsed;

        if (!read_line(prompt, line, sizeof(line))) {
            return false;
        }
        if (line[0] == '\0') {
            puts("  Please enter a number.");
            continue;
        }

        parsed = strtol(line, &end, 10);
        if (end == line) {
            puts("  That is not a number.");
            continue;
        }
        while (*end == ' ' || *end == '\t') {
            end++;
        }
        if (*end != '\0') {
            puts("  That is not a number.");
            continue;
        }
        if (parsed < (long)min_value || parsed > (long)max_value) {
            printf("  Enter a value between %d and %d.\n", min_value,
                   max_value);
            continue;
        }
        *value = (int)parsed;
        return true;
    }
}

/* ------------------------------------------------------------------ */
/* Presentation                                                       */
/* ------------------------------------------------------------------ */

static double average_wait(const Lift *lift)
{
    if (lift->served_count == 0UL) {
        return 0.0;
    }
    return (double)lift->total_wait_ticks / (double)lift->served_count;
}

static void show_queue(const Lift *lift)
{
    int i;

    printf("Queue (%d):", lift->request_count);
    if (lift->request_count == 0) {
        printf(" empty");
    }
    for (i = 0; i < lift->request_count; i++) {
        printf(" %d", lift->requests[i].floor);
    }
    putchar('\n');
}

static void show_status(const Lift *lift)
{
    char row[80];

    printf("\n+---------------------------------------------------+\n");
    snprintf(row, sizeof(row), "clock %-4lu s   state %-13s  floor %2d",
             lift->clock, lift_state_name(lift->state), lift->current_floor);
    printf("| %-49s |\n", row);
    snprintf(row, sizeof(row), "target %-3d     dir %-10s    queue %2d",
             lift->target_floor, lift_direction_name(lift->direction),
             lift->request_count);
    printf("| %-49s |\n", row);
    snprintf(row, sizeof(row), "served %-3lu     avg %5.1f s     stops %2lu",
             lift->served_count, average_wait(lift), lift->stops);
    printf("| %-49s |\n", row);
    puts("+---------------------------------------------------+");
    show_queue(lift);
}

static void show_menu(const Lift *lift)
{
    printf("\n===== Single-Lift Controller v1.0 =====\n");
    printf(" t=%lu s | %s | floor %d | queue %d\n", lift->clock,
           lift_state_name(lift->state), lift->current_floor,
           lift->request_count);
    puts(" 1) Request a floor");
    puts(" 2) Advance time");
    puts(" 3) Show status");
    puts(" 4) Emergency stop");
    puts(" 5) Clear emergency");
    puts(" 6) Help");
    puts(" 0) Exit");
}

static void show_help(void)
{
    puts("\nHow to use v1.0");
    puts("  - Request adds a destination button; duplicates are rejected.");
    puts("  - Advance runs the FSM for N simulated seconds and prints only");
    puts("    the events that occurred (arrival, doors, service).");
    puts("  - Emergency latches the fault; the lift will not move until it");
    puts("    is cleared.  Pending destinations are kept.");
    puts("  - Time: 1 tick = 1 s, 2 s per floor, doors 3 s open / 1 s close.");
    puts("  - Every event is also written to v1_session.log.");
}

static void report_events(const Lift *lift, LiftEventMask events)
{
    if (events & LIFT_EV_ARRIVED) {
        printf("  t=%3lu  arrived at floor %d\n", lift->clock,
               lift->current_floor);
        log_line("[%06lu] arrived floor %d", lift->clock,
                 lift->current_floor);
    }
    if (events & LIFT_EV_DOORS_OPENED) {
        printf("  t=%3lu  doors opening\n", lift->clock);
        log_line("[%06lu] doors opening", lift->clock);
    }
    if (events & LIFT_EV_SERVED) {
        printf("  t=%3lu  served floor %d after %lu s\n", lift->clock,
               lift->last_served_floor, lift->last_wait_ticks);
        log_line("[%06lu] served floor %d wait=%lu s", lift->clock,
                 lift->last_served_floor, lift->last_wait_ticks);
    }
    if (events & LIFT_EV_DOORS_CLOSED) {
        printf("  t=%3lu  doors closed\n", lift->clock);
        log_line("[%06lu] doors closed", lift->clock);
    }
    if (events & LIFT_EV_TURNED) {
        printf("  t=%3lu  direction now %s\n", lift->clock,
               lift_direction_name(lift->direction));
        log_line("[%06lu] direction %s", lift->clock,
                 lift_direction_name(lift->direction));
    }
}

/* ------------------------------------------------------------------ */
/* Menu actions                                                       */
/* ------------------------------------------------------------------ */

static void action_request(Lift *lift)
{
    int floor;

    if (lift->state == LIFT_EMERGENCY) {
        puts("Lift is out of service; clear the emergency first.");
        return;
    }
    if (!read_int("Floor (1-13): ", FLOOR_MIN, FLOOR_MAX, &floor)) {
        return;
    }
    if (lift_has_request(lift, floor)) {
        printf("Floor %d is already requested.\n", floor);
        return;
    }
    if (lift_pending(lift) >= LIFT_QUEUE_CAP) {
        puts("Request queue is full.");
        return;
    }
    if (!lift_request(lift, floor)) {
        puts("Request rejected.");
        return;
    }
    printf("Request accepted: floor %d at t=%lu s.\n", floor, lift->clock);
    log_line("[%06lu] request floor %d", lift->clock, floor);
}

static void action_advance(Lift *lift)
{
    int seconds;
    int i;

    if (lift->state == LIFT_EMERGENCY) {
        puts("Lift is out of service; clear the emergency first.");
        return;
    }
    if (!read_int("Seconds to advance (1-600): ", 1, 600, &seconds)) {
        return;
    }

    for (i = 0; i < seconds; i++) {
        LiftEventMask events = lift_step(lift);
        report_events(lift, events);
    }

    printf("Advanced %d s.  Now t=%lu, %s at floor %d.\n", seconds,
           lift->clock, lift_state_name(lift->state), lift->current_floor);
    log_line("[%06lu] advanced %d s: floor %d %s queue %d", lift->clock,
             seconds, lift->current_floor, lift_state_name(lift->state),
             lift->request_count);
}

static void action_emergency(Lift *lift)
{
    if (lift->state == LIFT_EMERGENCY) {
        puts("Emergency is already active.");
        return;
    }
    (void)lift_trigger_emergency(lift);
    printf("EMERGENCY: lift stopped at floor %d.  "
           "Pending calls are kept.\n", lift->current_floor);
    log_line("[%06lu] EMERGENCY at floor %d", lift->clock,
             lift->current_floor);
}

static void action_clear_emergency(Lift *lift)
{
    if (lift->state != LIFT_EMERGENCY) {
        puts("There is no active emergency.");
        return;
    }
    (void)lift_resolve_emergency(lift);
    printf("Emergency cleared.  Lift is idle at floor %d.\n",
           lift->current_floor);
    log_line("[%06lu] emergency cleared", lift->clock);
}

/* ------------------------------------------------------------------ */
/* Entry point                                                        */
/* ------------------------------------------------------------------ */

int main(void)
{
    Lift lift;
    bool running = true;

    lift_init(&lift, FLOOR_MIN);
    log_open();

    puts("ELEC2645 Unit 2 - Single-Lift Controller v1.0");
    puts("13 floors | 2 s/floor | doors 3 s open, 1 s close");
    puts("Log file: v1_session.log");

    while (running) {
        int choice;

        show_menu(&lift);
        if (!read_int("Choice: ", 0, 6, &choice)) {
            puts("\nInput closed.");
            break;
        }

        switch (choice) {
        case 0:
            running = false;
            break;
        case 1:
            action_request(&lift);
            break;
        case 2:
            action_advance(&lift);
            break;
        case 3:
            show_status(&lift);
            break;
        case 4:
            action_emergency(&lift);
            break;
        case 5:
            action_clear_emergency(&lift);
            break;
        case 6:
            show_help();
            break;
        default:
            break;
        }
    }

    printf("\nSession summary: %lu served, average wait %.1f s.\n",
           lift.served_count, average_wait(&lift));
    log_close(&lift);
    puts("Goodbye.");
    return 0;
}
