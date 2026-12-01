/* SPDX-License-Identifier: GPL-3.0-or-later */

#ifndef DUALSENSE_PS5_DEADZONE_H
#define DUALSENSE_PS5_DEADZONE_H

#include "app_log.h"
#include "fw_profiles.h"

#include <sys/types.h>

enum { MAX_HOOK_FN = 5 };

typedef struct {
    uintptr_t base;
    uintptr_t cave;
    size_t cave_length;
    bool ready;
    bool applied;
} DeadzoneDiagnostics;

typedef struct {
    DeadzoneDiagnostics diagnostics;
    uintptr_t hook_fn_entry[MAX_HOOK_FN];
    uintptr_t hook_fn_internal[MAX_HOOK_FN];
    int hook_fn_jmpoff[MAX_HOOK_FN];
    int hook_fn_mode[MAX_HOOK_FN];
    unsigned char hook_fn_saved[MAX_HOOK_FN][16];
    int hook_fn_n;
    int radius[2];
} Ps5Deadzone;

void ps5_deadzone_reset(Ps5Deadzone *deadzone);
void ps5_deadzone_prepare(Ps5Deadzone *deadzone, pid_t pid, const FwProfile *profile, AppLog *log);
int ps5_deadzone_apply(Ps5Deadzone *deadzone, pid_t pid, const FwProfile *profile, AppLog *log,
                       int left, int right);
int ps5_deadzone_disable(Ps5Deadzone *deadzone, pid_t pid, AppLog *log);

#endif
