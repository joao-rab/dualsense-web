/* SPDX-License-Identifier: GPL-3.0-or-later */

#include "app.h"
#include "ps5_platform.h"
#include "web.h"

#include <errno.h>
#include <signal.h>
#include <string.h>
#include <unistd.h>

#define PROC_NAME "dualsense-web.elf"

int main(void)
{
    static App app;
    signal(SIGPIPE, SIG_IGN);
    ps5_set_payload_name(PROC_NAME);
    app_init(&app, ps5_clock_ms());

    /* On ELF re-upload, stop the previous instance to free port 3333. */
    for (pid_t old; (old = ps5_find_process(PROC_NAME, getpid(), NULL)) > 0;) {
        app_log_event(&app.log, L_KILL_OLD, (int)old);
        if (kill(old, SIGKILL)) {
            break;
        }
        ps5_sleep(500000);
    }

    int listener = web_start();
    for (int tries = 0; listener < 0 && tries < 6; ++tries) {
        ps5_sleep(500000);
        listener = web_start();
    }
    if (listener < 0) {
        const int error = errno;
        app_log_event(&app.log, L_PORT_ERR, WEB_PORT, error, strerror(error));
        app_log_notify(&app.log, MSG_PORT_BUSY);
        app_log_close(&app.log);
        return 1;
    }
    app_log_event(&app.log, L_HTTP, WEB_PORT);
    app_log_notify(&app.log, MSG_READY);
    if (!app.firmware.profile->verified) {
        app_log_notify(&app.log, MSG_FW_UNVERIFIED, app.firmware.text);
    }

    while (!app.quit_requested) {
        const uint64_t now = ps5_clock_ms();
        web_pump(listener, &app, now);
        app_tick(&app, now);
        ps5_sleep(5000);
    }

    app_shutdown(&app);
    app_log_event(&app.log, L_CLOSING, WEB_PORT);
    app_log_notify(&app.log, MSG_EXIT);
    close(listener);
    app_log_close(&app.log);
    return 0;
}
