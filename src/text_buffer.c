/* SPDX-License-Identifier: GPL-3.0-or-later */

#include "text_buffer.h"

#include <stdarg.h>
#include <stdio.h>

void text_buffer_append(TextBuffer *buffer, const char *format, ...)
{
    if (buffer->overflow) {
        return;
    }
    va_list args;
    va_start(args, format);
    const size_t available = buffer->capacity - buffer->used;
    const int count = vsnprintf(buffer->data + buffer->used, available, format, args);
    va_end(args);
    if (count < 0 || (size_t)count >= available) {
        buffer->overflow = true;
        return;
    }
    buffer->used += (size_t)count;
}
