/* SPDX-License-Identifier: GPL-3.0-or-later */

#ifndef DUALSENSE_TEXT_BUFFER_H
#define DUALSENSE_TEXT_BUFFER_H

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    char *data;
    size_t capacity;
    size_t used;
    bool overflow;
} TextBuffer;

void text_buffer_append(TextBuffer *buffer, const char *format, ...)
    __attribute__((format(printf, 2, 3)));

#endif
