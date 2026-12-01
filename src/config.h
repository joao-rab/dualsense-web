/* SPDX-License-Identifier: GPL-3.0-or-later */

#ifndef DUALSENSE_CONFIG_H
#define DUALSENSE_CONFIG_H

#include <stdbool.h>

#ifndef CONFIG_DIR
#define CONFIG_DIR "/data/antidrift"
#endif
#define CONFIG_PATH CONFIG_DIR "/config.json"

typedef struct {
    bool enabled;
    int direction;
    int aperture;
} ConePreview;

typedef struct {
    bool auto_apply;
    int left;
    int right;
    int language;
    ConePreview cone[2];
} Config;

int config_clamp_radius(int radius);
bool config_has_cone(const Config *config);
int config_load(Config *config);
int config_save(const Config *config);

#endif
