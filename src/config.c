/* SPDX-License-Identifier: GPL-3.0-or-later */

#include "config.h"

#include "i18n.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

/* ---- persistent configuration (/data/antidrift/config.json) ------- */
/*
 * {"auto": true, "left": 26, "right": 0, "lang": "en"}
 * auto applies the deadzone to each game as it opens, even with the dashboard closed.
 * left and right are the stick radii (0-127). lang sets the dashboard and
 * notification language (en, pt, es, fr, de, default en). The app loads this file
 * at startup and rewrites it when the dashboard applies, saves, or toggles auto.
 */

int config_clamp_radius(int radius)
{
    return radius < 0 ? 0 : (radius > 127 ? 127 : radius);
}

/* finds a number or boolean by key in a simple JSON object */
static int cfg_field(const char *json, const char *key, int *out)
{
    char pat[32];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char *p = strstr(json, pat);
    if (!p) return -1;
    p = strchr(p + strlen(pat), ':');
    if (!p) return -1;
    ++p;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') ++p;
    if (!strncmp(p, "true", 4))  { *out = 1; return 0; }
    if (!strncmp(p, "false", 5)) { *out = 0; return 0; }
    char *end;
    long v = strtol(p, &end, 10);
    if (end == p || v < INT_MIN || v > INT_MAX) return -1;
    *out = (int)v;
    return 0;
}

/* finds a string by key and copies up to cap-1 bytes */
static int cfg_string(const char *json, const char *key, char *out, size_t cap)
{
    char pat[32];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char *p = strstr(json, pat);
    if (!p) return -1;
    p = strchr(p + strlen(pat), ':');
    if (!p) return -1;
    p = strchr(p, '"');
    if (!p) return -1;
    ++p;
    size_t n = 0;
    while (p[n] && p[n] != '"' && n + 1 < cap) { out[n] = p[n]; ++n; }
    out[n] = '\0';
    return 0;
}

bool config_has_cone(const Config *config)
{
    return config->cone[0].enabled || config->cone[1].enabled;
}

static ConePreview load_cone(const char *json, const char *mode_key,
                             const char *direction_key, const char *aperture_key)
{
    ConePreview cone = { .aperture = 40 };
    char mode[8];
    int value;
    if (!cfg_string(json, mode_key, mode, sizeof(mode))) {
        cone.enabled = strcmp(mode, "cone") == 0;
    }
    if (!cfg_field(json, direction_key, &value) && value >= 0 && value < 360) {
        cone.direction = value;
    }
    if (!cfg_field(json, aperture_key, &value) && value >= 1 && value <= 180) {
        cone.aperture = value;
    }
    return cone;
}

int config_load(Config *config)
{
    *config = (Config) {
        .language = LANG_EN,
        .cone = {{ .aperture = 40 }, { .aperture = 40 }}
    };
    FILE *file = fopen(CONFIG_PATH, "r");
    if (!file) {
        return -1;
    }
    char buf[512];
    const size_t n = fread(buf, 1, sizeof(buf) - 1, file);
    fclose(file);
    buf[n] = '\0';

    int value;
    if (!cfg_field(buf, "auto", &value)) {
        config->auto_apply = value != 0;
    }
    if (!cfg_field(buf, "left", &value)) {
        config->left = config_clamp_radius(value);
    }
    if (!cfg_field(buf, "right", &value)) {
        config->right = config_clamp_radius(value);
    }
    config->cone[0] = load_cone(buf, "leftMode", "leftDirection", "leftAperture");
    config->cone[1] = load_cone(buf, "rightMode", "rightDirection", "rightAperture");
    char code[8];
    if (!cfg_string(buf, "lang", code, sizeof(code))) {
        const int language = language_from_code(code);
        if (language >= 0) {
            config->language = language;
        }
    }
    return 0;
}

int config_save(const Config *config)
{
    mkdir(CONFIG_DIR, 0777); /* an existing directory is fine */
    FILE *file = fopen(CONFIG_PATH ".tmp", "w");
    if (!file) {
        return -1;
    }
    fprintf(file, "{\n  \"auto\": %s,\n  \"left\": %d,\n  \"right\": %d,\n  \"lang\": \"%s\",\n"
            "  \"leftMode\": \"%s\",\n  \"leftDirection\": %d,\n  \"leftAperture\": %d,\n"
            "  \"rightMode\": \"%s\",\n  \"rightDirection\": %d,\n  \"rightAperture\": %d\n}\n",
            config->auto_apply ? "true" : "false", config->left, config->right,
            lang_codes[config->language], config->cone[0].enabled ? "cone" : "circle",
            config->cone[0].direction, config->cone[0].aperture,
            config->cone[1].enabled ? "cone" : "circle", config->cone[1].direction,
            config->cone[1].aperture);
    int bad = fflush(file) != 0;
    bad |= fclose(file) != 0;
    return bad || rename(CONFIG_PATH ".tmp", CONFIG_PATH) ? -1 : 0;
}
