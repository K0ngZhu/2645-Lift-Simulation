/**
 * @file    ui.c
 * @brief   Console prompts, status display and text log for V2.
 */
#include "ui.h"

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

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

bool ui_prompt_int(const char *prompt, int min_value, int max_value,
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

bool ui_prompt_direction(Direction *direction)
{
    char line[32];

    for (;;) {
        if (!read_line("Direction (u/d): ", line, sizeof(line))) {
            return false;
        }
        if (line[0] == 'u' || line[0] == 'U') {
            *direction = DIR_UP;
            return true;
        }
        if (line[0] == 'd' || line[0] == 'D') {
            *direction = DIR_DOWN;
            return true;
        }
        puts("  Enter u or d.");
    }
}

bool ui_prompt_menu(MenuChoice *choice, const System *sys)
{
    int value;

    printf("\n[%lu s] %s  floor %d  queue %d\n", sys->clock,
           lift_state_name(sys->lift.state), sys->lift.current_floor,
           sys->lift.count);
    puts("1 hall call  2 cabin call  3 advance  4 status  0 exit");
    if (!ui_prompt_int("Choice: ", 0, 4, &value)) {
        return false;
    }
    *choice = (MenuChoice)value;
    return true;
}

void ui_status(const System *sys)
{
    printf("\nt=%lu s  %s  floor %d  target %d  queue %d\n", sys->clock,
           lift_state_name(sys->lift.state), sys->lift.current_floor,
           sys->lift.target_floor, sys->lift.count);
}

void ui_served(const ServedLog *log)
{
    int i;

    if (log == NULL || log->count == 0) {
        puts("  (no requests served)");
        return;
    }
    printf("  %-4s %-5s %-6s %s\n", "id", "floor", "type", "wait");
    for (i = 0; i < log->count; i++) {
        const ServedRecord *record = &log->items[i];

        printf("  #%-3ld %-5d %-6s %lu s\n", record->request_id,
               record->floor, request_type_name(record->type),
               record->wait_ticks);
    }
    if (log->dropped > 0) {
        printf("  (%d records not shown)\n", log->dropped);
    }
}

void ui_message(const char *format, ...)
{
    va_list args;

    va_start(args, format);
    vprintf(format, args);
    va_end(args);
    putchar('\n');
}

void ui_error(const char *format, ...)
{
    va_list args;

    fputs("Error: ", stdout);
    va_start(args, format);
    vprintf(format, args);
    va_end(args);
    putchar('\n');
}

/* ---- log ---------------------------------------------------------- */

bool log_open(LogFile *log, const char *path)
{
    if (log == NULL || path == NULL) {
        return false;
    }
    log->stream = fopen(path, "w");
    return log->stream != NULL;
}

void log_close(LogFile *log)
{
    if (log != NULL && log->stream != NULL) {
        fclose(log->stream);
        log->stream = NULL;
    }
}

void log_line(LogFile *log, const System *sys, const char *format, ...)
{
    va_list args;

    if (log == NULL || log->stream == NULL || sys == NULL) {
        return;
    }
    fprintf(log->stream, "[%06lu] ", sys->clock);
    va_start(args, format);
    vfprintf(log->stream, format, args);
    va_end(args);
    fputc('\n', log->stream);
}

void log_header(LogFile *log, const System *sys)
{
    if (log == NULL || log->stream == NULL) {
        return;
    }
    fprintf(log->stream, "=== V2 single-lift log, 2026-12-06 ===\n");
    fprintf(log->stream, "floors=%d..%d queue=%d tick=1s\n",
            FLOOR_MIN, FLOOR_MAX, LIFT_QUEUE_CAP);
    log_line(log, sys, "start floor %d", sys->lift.current_floor);
}

void log_served(LogFile *log, const System *sys, const ServedLog *records)
{
    int i;

    if (records == NULL) {
        return;
    }
    for (i = 0; i < records->count; i++) {
        const ServedRecord *record = &records->items[i];

        log_line(log, sys, "served #%ld floor %d %s wait=%lu",
                 record->request_id, record->floor,
                 request_type_name(record->type), record->wait_ticks);
    }
}

void log_summary(LogFile *log, const System *sys)
{
    double average;

    if (log == NULL || sys == NULL) {
        return;
    }
    average = sys->served ? (double)sys->total_wait / (double)sys->served
                          : 0.0;
    log_line(log, sys, "end: created=%lu served=%lu rejected=%lu avg=%.1f "
             "worst=%lu", sys->created, sys->served, sys->rejected, average,
             sys->worst_wait);
}
