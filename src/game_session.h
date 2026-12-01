/* SPDX-License-Identifier: GPL-3.0-or-later */

#ifndef DUALSENSE_GAME_SESSION_H
#define DUALSENSE_GAME_SESSION_H

#include "ps5_deadzone.h"

#include <sys/time.h>

typedef enum {
    GAME_WAITING, GAME_UNCHANGED, GAME_OPENED, GAME_CLOSED
} GameTick;

typedef struct {
    pid_t pid;
    bool hook_ready;
    bool applied;
    int radius[2];
} GameSnapshot;

typedef struct {
    pid_t pid;
    struct timeval started;
    uint64_t seen_at;
    uint64_t next_check;
    int attempts;
    Ps5Deadzone deadzone;
} GameSession;

void game_session_init(GameSession *game, uint64_t now);
GameTick game_session_tick(GameSession *game, const FwProfile *profile, AppLog *log, uint64_t now);
bool game_session_preparation_exhausted(const GameSession *game);
GameSnapshot game_session_snapshot(const GameSession *game);

#endif
