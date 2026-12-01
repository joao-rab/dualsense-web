/* SPDX-License-Identifier: GPL-3.0-or-later */

#ifndef DUALSENSE_FW_REPORT_H
#define DUALSENSE_FW_REPORT_H

#include "fw_profiles.h"
#include "pad.h"
#include "ps5_deadzone.h"

size_t fw_report_build(char *buffer, size_t capacity, const FirmwareInfo *firmware,
                       const PadDiagnostics *shell, pid_t game_pid,
                       const DeadzoneDiagnostics *game, const char *app_version);

#endif
