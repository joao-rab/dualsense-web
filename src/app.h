/* SPDX-License-Identifier: GPL-3.0-or-later */

#ifndef DUALSENSE_APP_H
#define DUALSENSE_APP_H

#include "calibration.h"
#include "config.h"
#include "game_session.h"
#include "pad.h"

#define APP_VERSION "1.0"

typedef struct App {
    AppLog log;
    Config config;
    FirmwareInfo firmware;
    Pad pad;
    GameSession game;
    Calibration calibration;
    bool auto_pending;
    bool quit_requested;
} App;

typedef struct {
    PadSnapshot pad;
    GameSnapshot game;
    CalibrationStatus calibration;
    unsigned int remaining_ms;
    int rest_samples;
    int recommended[2];
    Config config;
    const FirmwareInfo *firmware;
    const AppLog *log;
} AppSnapshot;

void app_init(App *app, uint64_t now);
void app_tick(App *app, uint64_t now);
void app_shutdown(App *app);
int app_calibrate(App *app, uint64_t now);
int app_apply(App *app, int left, int right);
int app_disable(App *app);
int app_set_config(App *app, int auto_flag, int left, int right,
                   const ConePreview cone[2]);
int app_set_language(App *app, const char *code);
void app_request_quit(App *app);
AppSnapshot app_snapshot(const App *app, uint64_t now);
PadSnapshot app_pad_snapshot(const App *app);
size_t app_fw_report(const App *app, char *buffer, size_t capacity);

#endif
