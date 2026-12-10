/**
 * @file    ui.h
 * @brief   Console menu, input validation, status display and log for V3.
 *
 * UI and file output are deliberately combined in this lean build; the
 * lift/scheduler layers still contain no console or file I/O.
 */
#ifndef UI_H
#define UI_H

#include <stdbool.h>
#include <stdio.h>

#include "scheduler.h"

typedef enum {
    MENU_EXIT = 0,
    MENU_HALL_CALL = 1,
    MENU_CABIN_CALL = 2,
    MENU_ADVANCE = 3,
    MENU_STATUS = 4
} MenuChoice;

typedef struct {
    FILE *stream;
} LogFile;

bool ui_prompt_menu(MenuChoice *choice, const System *sys);
bool ui_prompt_int(const char *prompt, int min_value, int max_value,
                   int *value);
bool ui_prompt_direction(Direction *direction);
bool ui_prompt_lift(int *lift_id);
void ui_status(const System *sys);
void ui_served(const ServedLog *log);
void ui_message(const char *format, ...);
void ui_error(const char *format, ...);

bool log_open(LogFile *log, const char *path);
void log_close(LogFile *log);
void log_line(LogFile *log, const System *sys, const char *format, ...);
void log_header(LogFile *log, const System *sys);
void log_served(LogFile *log, const System *sys, const ServedLog *records);
void log_summary(LogFile *log, const System *sys);

#endif /* UI_H */
