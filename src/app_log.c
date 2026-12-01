/* SPDX-License-Identifier: GPL-3.0-or-later */

#define DUALSENSE_I18N_IMPLEMENTATION
#include "app_log.h"

#include "ps5_platform.h"

#include <ctype.h>
#include <stdarg.h>
#include <string.h>

int language_from_code(const char *code)
{
    for (int i = 0; i < LANG_COUNT; ++i) {
        if (!strncmp(code, lang_codes[i], 2) && !isalpha((unsigned char)code[2])) {
            return i;
        }
    }
    return -1;
}

void app_log_open(AppLog *log)
{
    log->next = 0;
    log->used = 0;
    log->revision = 0;
    log->language = LANG_EN;
    log->file = fopen("/data/dualsense-web.log", "w");
}

void app_log_close(AppLog *log)
{
    if (log->file) {
        fclose(log->file);
        log->file = NULL;
    }
}

void app_log_notify(const AppLog *log, int id, ...)
{
    char text[256];
    va_list args;
    va_start(args, id);
    vsnprintf(text, sizeof(text), messages[id][log->language], args);
    va_end(args);
    ps5_notify(text);
}

/* Keep all translations so switching languages also updates previous entries. */
void app_log_event(AppLog *log, int id, ...)
{
    va_list args;
    va_start(args, id);
    for (int l = 0; l < LANG_COUNT; ++l) {
        va_list copy;
        va_copy(copy, args);
        vsnprintf(log->items[l][log->next], APP_LOG_WIDTH, log_formats[id][l], copy);
        va_end(copy);
    }
    va_end(args);
    const char *entry = log->items[log->language][log->next];
    log->next = (log->next + 1) % APP_LOG_LIMIT;
    if (log->used < APP_LOG_LIMIT) {
        ++log->used;
    }
    ++log->revision;
    FILE *out = log->file ? log->file : stdout;
    fprintf(out, "%s\n", entry);
    fflush(out);
}

const char *app_log_line(const AppLog *log, size_t index)
{
    const size_t first = (log->next + APP_LOG_LIMIT - log->used) % APP_LOG_LIMIT;
    return log->items[log->language][(first + index) % APP_LOG_LIMIT];
}
