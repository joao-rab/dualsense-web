/* SPDX-License-Identifier: GPL-3.0-or-later */

#ifndef DUALSENSE_PAD_H
#define DUALSENSE_PAD_H

#include "app_log.h"
#include "fw_profiles.h"
#include "pad_sample.h"

#include <sys/types.h>

enum { PAD_MAX_SAMPLE = 256, PAD_MAX_CANDIDATES = 64 };

typedef enum {
    PAD_NO_SHELL, PAD_NO_LIBRARY, PAD_SEARCHING, PAD_DISCONNECTED, PAD_LIVE
} PadStatus;

typedef struct {
    PadStatus status;
    PadSample sample;
    unsigned int samples;
    unsigned int timestamp_changes;
} PadSnapshot;

typedef struct {
    pid_t pid;
    uintptr_t base;
    uintptr_t sample_address;
} PadDiagnostics;

typedef struct {
    uintptr_t addr;
    uint64_t ts;
    uint8_t min[PAD_AXES];
    uint8_t max[PAD_AXES];
    bool advanced;
} PadCandidate;

typedef struct {
    const FwProfile *profile;
    AppLog *log;
    PadSnapshot snapshot;
    PadDiagnostics diagnostics;
    uint64_t last_timestamp;
    uint64_t last_change;
    PadCandidate candidates[PAD_MAX_CANDIDATES];
    int candidate_count;
    uint64_t motion_until;
    uint64_t next_discovery;
    uint64_t next_sample;
} Pad;

void pad_init(Pad *pad, const FwProfile *profile, AppLog *log, uint64_t now);
bool pad_tick(Pad *pad, uint64_t now);

#endif
