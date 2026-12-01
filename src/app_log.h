/* SPDX-License-Identifier: GPL-3.0-or-later */

#ifndef DUALSENSE_APP_LOG_H
#define DUALSENSE_APP_LOG_H

#include "i18n.h"

#include <stddef.h>
#include <stdio.h>

enum { APP_LOG_LIMIT = 48, APP_LOG_WIDTH = 240 };

typedef struct {
    char items[LANG_COUNT][APP_LOG_LIMIT][APP_LOG_WIDTH];
    size_t next;
    size_t used;
    unsigned int revision;
    int language;
    FILE *file;
} AppLog;

void app_log_open(AppLog *log);
void app_log_close(AppLog *log);
void app_log_event(AppLog *log, int id, ...);
void app_log_notify(const AppLog *log, int id, ...);
const char *app_log_line(const AppLog *log, size_t index);

#endif
