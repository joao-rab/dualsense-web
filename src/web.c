/* SPDX-License-Identifier: GPL-3.0-or-later */

#include "web.h"

#include "app.h"
#include "text_buffer.h"
#include "page.generated.h"

#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <unistd.h>

enum { CLIENT_LIMIT = 6, CLIENT_TIMEOUT_MS = 2000, HEADER_CAPACITY = 384 };

typedef struct {
    bool active;
    int socket;
    uint64_t deadline;
    char request[2048];
    size_t received;
    char header[HEADER_CAPACITY];
    size_t header_size;
    char state[WEB_STATE_CAPACITY];
    const char *body;
    size_t body_size;
    size_t sent;
} Client;

static Client clients[CLIENT_LIMIT];

static int nonblocking(int socket_fd)
{
    const int flags = fcntl(socket_fd, F_GETFL);
    return flags < 0 ? -1 : fcntl(socket_fd, F_SETFL, flags | O_NONBLOCK);
}

int web_start(void)
{
    const int listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener < 0) {
        return -1;
    }

    const int reuse = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    const struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_port = htons(WEB_PORT),
        .sin_addr = { .s_addr = htonl(INADDR_ANY) }
    };
    if (nonblocking(listener) < 0 ||
        bind(listener, (const struct sockaddr *)&address, sizeof(address)) < 0 ||
        listen(listener, CLIENT_LIMIT) < 0) {
        const int error = errno;
        close(listener);
        errno = error;
        return -1;
    }
    return listener;
}

static void close_client(Client *client)
{
    close(client->socket);
    client->active = false;
}

static bool would_block(void)
{
    return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR;
}

static void response(Client *client, const char *status, const char *type,
                     const char *body, size_t size)
{
    const int header_size = snprintf(client->header, sizeof(client->header),
        "HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\n"
        "Connection: close\r\nCache-Control: no-store\r\n"
        "X-Content-Type-Options: nosniff\r\n"
        "Content-Security-Policy: default-src 'none'; style-src 'unsafe-inline'; "
        "script-src 'unsafe-inline'; connect-src 'self'; frame-ancestors 'none'\r\n\r\n",
        status, type, size);
    if (header_size < 0 || (size_t)header_size >= sizeof(client->header)) {
        close_client(client);
        return;
    }
    client->header_size = (size_t)header_size;
    client->body = body;
    client->body_size = size;
}

static void text_error(Client *client, const char *status, const char *message)
{
    response(client, status, "text/plain; charset=utf-8", message, strlen(message));
}

static bool has_action_header(const char *request, const char *action)
{
    const char *line = strstr(request, "\r\n");
    const char prefix[] = "X-Diagnostic-Action: ";
    const size_t prefix_len = sizeof(prefix) - 1;
    const size_t action_len = strlen(action);
    while (line) {
        line += 2;
        if (!*line || *line == '\r') {
            return false;
        }
        if (strncasecmp(line, prefix, prefix_len) == 0 &&
            strncmp(line + prefix_len, action, action_len) == 0 &&
            strncmp(line + prefix_len + action_len, "\r\n", 2) == 0) {
            return true;
        }
        line = strstr(line, "\r\n");
    }
    return false;
}

static void json_string(TextBuffer *json, const char *value)
{
    text_buffer_append(json, "\"");
    for (const unsigned char *p = (const unsigned char *)value; *p; ++p) {
        if (*p == '"' || *p == '\\') {
            text_buffer_append(json, "\\%c", *p);
        } else if (*p < 32) {
            text_buffer_append(json, "\\u%04x", (unsigned int)*p);
        } else {
            text_buffer_append(json, "%c", *p);
        }
    }
    text_buffer_append(json, "\"");
}

static const char *const pad_status_name[] = {
    [PAD_NO_SHELL] = "no_shell",
    [PAD_NO_LIBRARY] = "no_lib",
    [PAD_SEARCHING] = "searching",
    [PAD_DISCONNECTED] = "disconnected",
    [PAD_LIVE] = "live"
};

static const char *const calibration_status_name[] = {
    [CALIBRATION_IDLE] = "idle",
    [CALIBRATION_RUNNING] = "running",
    [CALIBRATION_INSUFFICIENT] = "insufficient",
    [CALIBRATION_MOVEMENT] = "movement",
    [CALIBRATION_COMPLETE] = "complete"
};

static size_t axes_json(const App *app, char *buffer, size_t capacity)
{
    const PadSnapshot pad = app_pad_snapshot(app);
    int n;
    if (pad.status == PAD_LIVE) {
        const uint8_t *axes = pad.sample.axes;
        n = snprintf(buffer, capacity, "{\"live\":1,\"axes\":[%u,%u,%u,%u]}",
            (unsigned int)axes[0], (unsigned int)axes[1],
            (unsigned int)axes[2], (unsigned int)axes[3]);
    } else {
        n = snprintf(buffer, capacity, "{\"live\":0}");
    }
    return (n > 0 && (size_t)n < capacity) ? (size_t)n : 0;
}

static size_t state_json(const App *app, char *buffer, size_t capacity, uint64_t now)
{
    const AppSnapshot state = app_snapshot(app, now);
    const FirmwareInfo *firmware = state.firmware;
    TextBuffer json = { .data = buffer, .capacity = capacity };
    text_buffer_append(&json, "{\"version\":\"" APP_VERSION " ELF\",\"status\":\"%s\",\"samples\":%u,"
        "\"timestampChanges\":%u,\"calibration\":\"%s\",\"remainingMs\":%u,"
        "\"restSamples\":%d,\"recommended\":[%d,%d],"
        "\"gamePid\":%d,\"hookReady\":%s,\"applied\":%s,\"appliedRadius\":[%d,%d],"
        "\"auto\":%s,\"cfgRadius\":[%d,%d],\"lang\":\"%s\","
        "\"cfgCone\":[{\"enabled\":%s,\"direction\":%d,\"aperture\":%d},"
        "{\"enabled\":%s,\"direction\":%d,\"aperture\":%d}],"
        "\"fw\":\"%s\",\"fwProfile\":\"%s\",\"fwVerified\":%s,"
        "\"logRevision\":%u,\"axes\":",
        pad_status_name[state.pad.status], state.pad.samples, state.pad.timestamp_changes,
        calibration_status_name[state.calibration], state.remaining_ms,
        state.rest_samples, state.recommended[0], state.recommended[1],
        (int)state.game.pid, state.game.hook_ready ? "true" : "false",
        state.game.applied ? "true" : "false", state.game.radius[0], state.game.radius[1],
        state.config.auto_apply ? "true" : "false", state.config.left, state.config.right,
        lang_codes[state.config.language],
        state.config.cone[0].enabled ? "true" : "false",
        state.config.cone[0].direction, state.config.cone[0].aperture,
        state.config.cone[1].enabled ? "true" : "false",
        state.config.cone[1].direction, state.config.cone[1].aperture,
        firmware->text, firmware->profile->label,
        firmware->profile->verified ? "true" : "false", state.log->revision);
    if (state.pad.status == PAD_LIVE) {
        const uint8_t *axes = state.pad.sample.axes;
        text_buffer_append(&json, "[%u,%u,%u,%u]", (unsigned int)axes[0], (unsigned int)axes[1],
                           (unsigned int)axes[2], (unsigned int)axes[3]);
    } else {
        text_buffer_append(&json, "null");
    }
    text_buffer_append(&json, ",\"logs\":[");
    for (size_t i = 0; i < state.log->used; ++i) {
        if (i) {
            text_buffer_append(&json, ",");
        }
        json_string(&json, app_log_line(state.log, i));
    }
    text_buffer_append(&json, "]}");
    return json.overflow ? 0 : json.used;
}

static bool parse_cone_preview(const char *query, ConePreview cone[2])
{
    int left, right, end = 0;
    const int matched = sscanf(query, "&lm=%1d&la=%3d&lw=%3d&rm=%1d&ra=%3d&rw=%3d%n",
        &left, &cone[0].direction, &cone[0].aperture,
        &right, &cone[1].direction, &cone[1].aperture, &end);
    if (matched != 6 || query[end] || left < 0 || left > 1 || right < 0 || right > 1) {
        return false;
    }
    for (int i = 0; i < 2; ++i) {
        if (cone[i].direction < 0 || cone[i].direction >= 360 ||
            cone[i].aperture < 1 || cone[i].aperture > 180) {
            return false;
        }
    }
    cone[0].enabled = left != 0;
    cone[1].enabled = right != 0;
    return true;
}

static void route(Client *client, App *app, uint64_t now)
{
    char method[8], path[96], version[16];
    if (sscanf(client->request, "%7s %95s %15s", method, path, version) != 3 ||
        strncmp(version, "HTTP/1.", 7) != 0) {
        text_error(client, "400 Bad Request", "Invalid request.");
    } else if (strcmp(method, "GET") == 0 && strcmp(path, "/") == 0) {
        response(client, "200 OK", "text/html; charset=utf-8", dashboard_html,
                 sizeof(dashboard_html) - 1);
    } else if (strcmp(method, "GET") == 0 && strcmp(path, "/api/state") == 0) {
        const size_t size = state_json(app, client->state, sizeof(client->state), now);
        if (!size) {
            text_error(client, "500 Internal Server Error", "State unavailable.");
        } else {
            response(client, "200 OK", "application/json; charset=utf-8", client->state, size);
        }
    } else if (strcmp(method, "GET") == 0 && strcmp(path, "/api/axes") == 0) {
        const size_t size = axes_json(app, client->state, sizeof(client->state));
        if (!size) {
            text_error(client, "500 Internal Server Error", "State unavailable.");
        } else {
            response(client, "200 OK", "application/json; charset=utf-8", client->state, size);
        }
    } else if (strcmp(method, "POST") == 0 && strcmp(path, "/api/calibrate") == 0) {
        if (!has_action_header(client->request, "calibrate")) {
            text_error(client, "403 Forbidden", "Dashboard actions only.");
        } else if (app_calibrate(app, now) < 0) {
            text_error(client, "409 Conflict", "Wait for the controller reading or the current measurement.");
        } else {
            text_error(client, "200 OK", "Measurement started.");
        }
    } else if (strcmp(method, "POST") == 0 && strcmp(path, "/api/quit") == 0) {
        if (!has_action_header(client->request, "quit")) {
            text_error(client, "403 Forbidden", "Dashboard actions only.");
        } else {
            app_request_quit(app);
            text_error(client, "200 OK", "Stopping the server.");
        }
    } else if (strcmp(method, "POST") == 0 && strncmp(path, "/api/apply", 10) == 0) {
        if (!has_action_header(client->request, "apply")) {
            text_error(client, "403 Forbidden", "Dashboard actions only.");
        } else {
            int l = 0, r = 0;
            const char *q = strchr(path, '?');
            if (q) {
                sscanf(q + 1, "l=%d&r=%d", &l, &r);
            }
            if (app_apply(app, l, r) == 0) {
                text_error(client, "200 OK", "Deadzone applied.");
            } else {
                text_error(client, "409 Conflict", "Failed to apply. See the logs.");
            }
        }
    } else if (strcmp(method, "POST") == 0 && strncmp(path, "/api/config", 11) == 0) {
        if (!has_action_header(client->request, "config")) {
            text_error(client, "403 Forbidden", "Dashboard actions only.");
        } else {
            int a = 0, l = 0, r = 0, end = 0;
            ConePreview cone[2];
            const char *q = strchr(path, '?');
            if (!q || sscanf(q + 1, "auto=%1d&l=%4d&r=%4d%n", &a, &l, &r, &end) != 3 ||
                (q[1 + end] && !parse_cone_preview(q + 1 + end, cone))) {
                text_error(client, "400 Bad Request", "Invalid parameters.");
            } else if (app_set_config(app, a, l, r, q[1 + end] ? cone : NULL) == 0) {
                text_error(client, "200 OK", "Settings saved.");
            } else {
                text_error(client, "500 Internal Server Error", "Failed to write the file. See the logs.");
            }
        }
    } else if (strcmp(method, "POST") == 0 && strncmp(path, "/api/lang?code=", 15) == 0) {
        if (!has_action_header(client->request, "lang")) {
            text_error(client, "403 Forbidden", "Dashboard actions only.");
        } else if (app_set_language(app, path + 15) == 0) {
            text_error(client, "200 OK", "Language saved.");
        } else {
            text_error(client, "400 Bad Request", "Invalid language or failed to save.");
        }
    } else if (strcmp(method, "POST") == 0 && strcmp(path, "/api/report") == 0) {
        if (!has_action_header(client->request, "report")) {
            text_error(client, "403 Forbidden", "Dashboard actions only.");
        } else {
            const size_t size = app_fw_report(app, client->state, sizeof(client->state));
            if (!size) {
                text_error(client, "500 Internal Server Error", "Report unavailable.");
            } else {
                response(client, "200 OK", "text/plain; charset=utf-8", client->state, size);
            }
        }
    } else if (strcmp(method, "POST") == 0 && strcmp(path, "/api/disable") == 0) {
        if (!has_action_header(client->request, "disable")) {
            text_error(client, "403 Forbidden", "Dashboard actions only.");
        } else if (app_disable(app) == 0) {
            text_error(client, "200 OK", "Deadzone disabled.");
        } else {
            text_error(client, "409 Conflict", "Disabled with warnings. See the logs.");
        }
    } else {
        text_error(client, "404 Not Found", "Not found.");
    }
}

static void receive_request(Client *client, App *app, uint64_t now)
{
    const size_t available = sizeof(client->request) - client->received - 1;
    const ssize_t count = recv(client->socket, client->request + client->received, available, 0);
    if (count <= 0) {
        if (count == 0 || !would_block()) {
            close_client(client);
        }
        return;
    }

    client->received += (size_t)count;
    client->request[client->received] = '\0';
    if (strstr(client->request, "\r\n\r\n")) {
        route(client, app, now);
    } else if (client->received == sizeof(client->request) - 1) {
        text_error(client, "431 Request Header Fields Too Large", "Request header too large.");
    }
}

static void send_response(Client *client)
{
    const bool sending_header = client->sent < client->header_size;
    const size_t offset = sending_header ? client->sent : client->sent - client->header_size;
    const char *data = sending_header ? client->header : client->body;
    const size_t size = sending_header ? client->header_size : client->body_size;
    const ssize_t count = send(client->socket, data + offset, size - offset, MSG_NOSIGNAL);
    if (count <= 0) {
        if (count == 0 || !would_block()) {
            close_client(client);
        }
        return;
    }
    client->sent += (size_t)count;
    if (client->sent == client->header_size + client->body_size) {
        close_client(client);
    }
}

void web_pump(int listener, App *app, uint64_t now)
{
    for (size_t i = 0; i < CLIENT_LIMIT; ++i) {
        Client *client = &clients[i];
        if (client->active && now >= client->deadline) {
            close_client(client);
        }
        if (!client->active) {
            const int socket_fd = accept(listener, NULL, NULL);
            if (socket_fd < 0) {
                continue;
            }
            if (nonblocking(socket_fd) < 0) {
                close(socket_fd);
                continue;
            }
            client->active = true;
            client->socket = socket_fd;
            client->deadline = now + CLIENT_TIMEOUT_MS;
            client->received = 0;
            client->header_size = 0;
            client->sent = 0;
        }
        if (!client->header_size) {
            receive_request(client, app, now);
        }
        if (client->active && client->header_size) {
            send_response(client);
        }
    }
}
