/* SPDX-License-Identifier: GPL-3.0-or-later */

#include "calibration.h"

enum { CENTER = 128, PREPARE_MS = 1500, MEASURE_MS = 4000 };

void calibration_init(Calibration *calibration)
{
    *calibration = (Calibration) { .recommended = {-1, -1} };
}

bool calibration_start(Calibration *calibration, uint64_t now)
{
    if (calibration->status == CALIBRATION_RUNNING) {
        return false;
    }
    *calibration = (Calibration) {
        .status = CALIBRATION_RUNNING,
        .recommended = {calibration->recommended[0], calibration->recommended[1]},
        .sample_after = now + PREPARE_MS,
        .finish_at = now + PREPARE_MS + MEASURE_MS
    };
    return true;
}

void calibration_add(Calibration *calibration, uint64_t now, const PadSample *sample)
{
    if (calibration->status != CALIBRATION_RUNNING ||
        now < calibration->sample_after || now >= calibration->finish_at) {
        return;
    }
    const uint8_t *axes = sample->axes;
    for (int i = 0; i < PAD_AXES; ++i) {
        if (!calibration->count || axes[i] < calibration->min[i]) {
            calibration->min[i] = axes[i];
        }
        if (!calibration->count || axes[i] > calibration->max[i]) {
            calibration->max[i] = axes[i];
        }
        calibration->sum[i] += axes[i];
    }
    for (int stick = 0; stick < 2; ++stick) {
        const int x = axes[stick * 2] - CENTER;
        const int y = axes[stick * 2 + 1] - CENTER;
        const int squared = x * x + y * y;
        if (squared > calibration->peak_squared[stick]) {
            calibration->peak_squared[stick] = squared;
        }
    }
    ++calibration->count;
}

static int radius_for(int squared)
{
    int radius = 0;
    while (radius * radius < squared) {
        ++radius;
    }
    const int with_margin = radius + 2;
    return with_margin <= 127 ? with_margin : 127;
}

bool calibration_tick(Calibration *calibration, uint64_t now)
{
    if (calibration->status != CALIBRATION_RUNNING || now < calibration->finish_at) {
        return false;
    }
    if (calibration->count < 100) {
        calibration->status = CALIBRATION_INSUFFICIENT;
        return true;
    }
    for (int i = 0; i < PAD_AXES; ++i) {
        if (calibration->max[i] - calibration->min[i] > 24) {
            calibration->status = CALIBRATION_MOVEMENT;
            return true;
        }
    }
    for (int stick = 0; stick < 2; ++stick) {
        calibration->recommended[stick] = radius_for(calibration->peak_squared[stick]);
    }
    calibration->status = CALIBRATION_COMPLETE;
    return true;
}

unsigned int calibration_remaining(const Calibration *calibration, uint64_t now)
{
    return calibration->status == CALIBRATION_RUNNING && calibration->finish_at > now
        ? (unsigned int)(calibration->finish_at - now) : 0;
}
