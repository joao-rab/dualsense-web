/* SPDX-License-Identifier: GPL-3.0-or-later */

#ifndef DUALSENSE_WEB_H
#define DUALSENSE_WEB_H

#include <stdint.h>

#define WEB_PORT 3333
#define WEB_STATE_CAPACITY 16000

struct App;

int web_start(void);
void web_pump(int listener, struct App *app, uint64_t now);

#endif
