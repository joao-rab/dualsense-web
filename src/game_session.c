/* SPDX-License-Identifier: GPL-3.0-or-later */

#include "game_session.h"

#include "ps5_platform.h"

enum { GAME_CHECK_MS = 1000, PREPARE_RETRY_MS = 2000, PREPARE_ATTEMPTS = 10 };

void game_session_init(GameSession *game, uint64_t now)
{
    *game = (GameSession) { .pid = -1, .next_check = now };
}

GameTick game_session_tick(GameSession *game, const FwProfile *profile, AppLog *log, uint64_t now)
{
    if (now < game->next_check) {
        return GAME_WAITING;
    }
    game->next_check = now + GAME_CHECK_MS;

    struct timeval started = {0};
    const pid_t pid = ps5_find_process("eboot.bin", -1, &started);
    if (pid <= 0) {
        if (game->pid <= 0) {
            return GAME_UNCHANGED;
        }
        app_log_event(log, L_GAME_CLOSED, (int)game->pid);
        game->pid = -1;
        ps5_deadzone_reset(&game->deadzone);
        return GAME_CLOSED;
    }

    if (pid != game->pid || started.tv_sec != game->started.tv_sec ||
        started.tv_usec != game->started.tv_usec) {
        ps5_deadzone_reset(&game->deadzone);
        game->pid = pid;
        game->started = started;
        game->seen_at = now;
        game->attempts = 1;
        ps5_deadzone_prepare(&game->deadzone, pid, profile, log);
        return GAME_OPENED;
    }

    /* libScePad may load after the game process first appears. */
    if (!game->deadzone.diagnostics.ready && game->attempts < PREPARE_ATTEMPTS &&
        now >= game->seen_at + (uint64_t)game->attempts * PREPARE_RETRY_MS) {
        ++game->attempts;
        ps5_deadzone_prepare(&game->deadzone, pid, profile, log);
    }
    return GAME_UNCHANGED;
}

bool game_session_preparation_exhausted(const GameSession *game)
{
    return !game->deadzone.diagnostics.ready && game->attempts >= PREPARE_ATTEMPTS;
}

GameSnapshot game_session_snapshot(const GameSession *game)
{
    return (GameSnapshot) {
        .pid = game->pid,
        .hook_ready = game->deadzone.diagnostics.ready,
        .applied = game->deadzone.diagnostics.applied,
        .radius = {game->deadzone.radius[0], game->deadzone.radius[1]}
    };
}
