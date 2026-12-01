/* SPDX-License-Identifier: GPL-3.0-or-later */

#ifndef DUALSENSE_PAD_SAMPLE_H
#define DUALSENSE_PAD_SAMPLE_H

#include <stdint.h>

enum { PAD_AXES = 4 };

typedef struct {
    uint8_t axes[PAD_AXES];
} PadSample;

#endif
