/* SPDX-License-Identifier: GPL-3.0-or-later */

#ifndef DUALSENSE_CALIBRATION_H
#define DUALSENSE_CALIBRATION_H

#include "pad_sample.h"

#include <stdbool.h>

typedef enum {
    CALIBRATION_IDLE, CALIBRATION_RUNNING, CALIBRATION_INSUFFICIENT,
    CALIBRATION_MOVEMENT, CALIBRATION_COMPLETE
} CalibrationStatus;

typedef struct {
    CalibrationStatus status;
    int count;
    int min[PAD_AXES];
    int max[PAD_AXES];
    int sum[PAD_AXES];
    int peak_squared[2];
    int recommended[2];
    uint64_t sample_after;
    uint64_t finish_at;
} Calibration;

void calibration_init(Calibration *calibration);
bool calibration_start(Calibration *calibration, uint64_t now);
void calibration_add(Calibration *calibration, uint64_t now, const PadSample *sample);
bool calibration_tick(Calibration *calibration, uint64_t now);
unsigned int calibration_remaining(const Calibration *calibration, uint64_t now);

#endif
