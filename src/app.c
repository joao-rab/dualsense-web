/* SPDX-License-Identifier: GPL-3.0-or-later */

#include "app.h"

#include "fw_report.h"
#include "ps5_platform.h"

#include <errno.h>

enum { AUTO_DELAY_MS = 3000 };

void app_init(App *app, uint64_t now)
{
    app_log_open(&app->log);
    if (config_load(&app->config) == 0) {
        const Config *config = &app->config;
        app->log.language = config->language;
        app_log_event(&app->log, config->auto_apply ? L_CFG_READ_ON : L_CFG_READ_OFF,
                      config->left, config->right, lang_codes[config->language]);
    } else {
        app_log_event(&app->log, L_CFG_MISSING, CONFIG_PATH);
    }
    app_log_event(&app->log, L_STARTED, APP_VERSION);

    FirmwareInfo *firmware = &app->firmware;
    firmware->raw = ps5_firmware_version();
    firmware->version = (uint16_t)(firmware->raw >> 16);
    snprintf(firmware->text, sizeof(firmware->text), "%x.%02x",
             (unsigned)(firmware->raw >> 24 & 0xff), (unsigned)(firmware->raw >> 16 & 0xff));
    firmware->profile = fw_profile_for(firmware->version);
    app_log_event(&app->log, L_FW, firmware->text);
    if (firmware->profile->verified) {
        app_log_event(&app->log, L_FW_PROFILE_OK, firmware->profile->label);
    } else {
        app_log_event(&app->log, L_FW_PROFILE_GENERIC, firmware->text);
    }

    pad_init(&app->pad, firmware->profile, &app->log, now);
    game_session_init(&app->game, now);
    calibration_init(&app->calibration);
    app->auto_pending = false;
    app->quit_requested = false;
}

static int save_config(App *app)
{
    const Config *config = &app->config;
    if (config_save(config) < 0) {
        app_log_event(&app->log, L_CFG_WRITE_FAIL, CONFIG_PATH, errno);
        return -1;
    }
    app_log_event(&app->log, config->auto_apply ? L_CFG_SAVED_ON : L_CFG_SAVED_OFF,
                  config->left, config->right, lang_codes[config->language]);
    return 0;
}

static int apply_deadzone(App *app, int left, int right)
{
    return ps5_deadzone_apply(&app->game.deadzone, app->game.pid, app->firmware.profile,
                              &app->log, left, right);
}

int app_apply(App *app, int left, int right)
{
    if (config_has_cone(&app->config)) {
        return -1;
    }
    const int result = apply_deadzone(app, left, right);
    if (result == 0) {
        app->config.left = config_clamp_radius(left);
        app->config.right = config_clamp_radius(right);
        save_config(app);
        app_log_notify(&app->log, MSG_APPLIED, app->config.left, app->config.right);
    }
    return result;
}

int app_disable(App *app)
{
    return ps5_deadzone_disable(&app->game.deadzone, app->game.pid, &app->log);
}

int app_set_config(App *app, int auto_flag, int left, int right,
                   const ConePreview cone[2])
{
    Config *config = &app->config;
    config->auto_apply = auto_flag != 0;
    config->left = config_clamp_radius(left);
    config->right = config_clamp_radius(right);
    if (cone) {
        config->cone[0] = cone[0];
        config->cone[1] = cone[1];
    }
    if (!config->auto_apply || config_has_cone(config)) {
        app->auto_pending = false;
    }

    const int result = save_config(app);
    if (result == 0) {
        app_log_notify(&app->log, config->auto_apply ? MSG_SAVED_ON : MSG_SAVED_OFF,
                       config->left, config->right);
    }
    const GameSnapshot game = game_session_snapshot(&app->game);
    if (config->auto_apply && !config_has_cone(config) && game.hook_ready && game.pid > 0 &&
        (config->left || config->right || game.applied) &&
        apply_deadzone(app, config->left, config->right) == 0) {
        app_log_event(&app->log, L_AUTO_OPEN_GAME, (int)game.pid);
        app_log_notify(&app->log, MSG_APPLIED, config->left, config->right);
    }
    return result;
}

int app_set_language(App *app, const char *code)
{
    const int language = language_from_code(code);
    if (language < 0) {
        return -1;
    }
    app->config.language = language;
    app->log.language = language;
    return save_config(app);
}

static void tick_game(App *app, uint64_t now)
{
    const GameTick tick = game_session_tick(&app->game, app->firmware.profile, &app->log, now);
    if (tick == GAME_WAITING) {
        return;
    }

    const GameSnapshot game = game_session_snapshot(&app->game);
    if (game.pid <= 0) {
        app->auto_pending = false;
        return;
    }
    const Config *config = &app->config;
    if (tick == GAME_OPENED) {
        app->auto_pending = config->auto_apply && !config_has_cone(config) &&
                            (config->left || config->right);
        if (app->auto_pending) {
            app_log_event(&app->log, L_AUTO_NEW_GAME, config->left, config->right, AUTO_DELAY_MS / 1000);
        }
    }
    if (!app->auto_pending) {
        return;
    }
    if (game.hook_ready && !game.applied && now >= app->game.seen_at + AUTO_DELAY_MS) {
        app->auto_pending = false;
        if (apply_deadzone(app, config->left, config->right) == 0) {
            app_log_event(&app->log, L_AUTO_OK, (int)game.pid);
            app_log_notify(&app->log, MSG_AUTO, config->left, config->right);
        } else {
            app_log_event(&app->log, L_AUTO_FAIL);
            app_log_notify(&app->log, MSG_AUTO_FAIL);
        }
    } else if (game_session_preparation_exhausted(&app->game)) {
        app->auto_pending = false;
        app_log_event(&app->log, L_AUTO_NO_TARGETS);
        app_log_notify(&app->log, MSG_AUTO_FAIL);
    }
}

int app_calibrate(App *app, uint64_t now)
{
    if (app->pad.snapshot.status != PAD_LIVE || !calibration_start(&app->calibration, now)) {
        return -1;
    }
    app_log_event(&app->log, L_MEASURE_REQ);
    return 0;
}

static void log_calibration(App *app)
{
    const Calibration *calibration = &app->calibration;
    switch (calibration->status) {
    case CALIBRATION_INSUFFICIENT:
        app_log_event(&app->log, L_MEASURE_FEW, calibration->count);
        break;
    case CALIBRATION_MOVEMENT:
        app_log_event(&app->log, L_MEASURE_MOVE);
        break;
    case CALIBRATION_COMPLETE:
        app_log_event(&app->log, L_MEASURE_REST, calibration->count,
            calibration->sum[0] / calibration->count, calibration->sum[1] / calibration->count,
            calibration->sum[2] / calibration->count, calibration->sum[3] / calibration->count);
        app_log_event(&app->log, L_MEASURE_SUGGEST,
                      calibration->recommended[0], calibration->recommended[1]);
        break;
    default:
        break;
    }
}

void app_tick(App *app, uint64_t now)
{
    tick_game(app, now);
    if (pad_tick(&app->pad, now)) {
        calibration_add(&app->calibration, now, &app->pad.snapshot.sample);
    }
    if (calibration_tick(&app->calibration, now)) {
        log_calibration(app);
    }
}

void app_request_quit(App *app)
{
    app->quit_requested = true;
    app_log_event(&app->log, L_QUIT_REQ);
}

void app_shutdown(App *app)
{
    app_disable(app);
}

AppSnapshot app_snapshot(const App *app, uint64_t now)
{
    return (AppSnapshot) {
        .pad = app_pad_snapshot(app),
        .game = game_session_snapshot(&app->game),
        .calibration = app->calibration.status,
        .remaining_ms = calibration_remaining(&app->calibration, now),
        .rest_samples = app->calibration.count,
        .recommended = {app->calibration.recommended[0], app->calibration.recommended[1]},
        .config = app->config,
        .firmware = &app->firmware,
        .log = &app->log
    };
}

PadSnapshot app_pad_snapshot(const App *app)
{
    return app->pad.snapshot;
}

size_t app_fw_report(const App *app, char *buffer, size_t capacity)
{
    return fw_report_build(buffer, capacity, &app->firmware, &app->pad.diagnostics,
                           app->game.pid, &app->game.deadzone.diagnostics, APP_VERSION);
}
