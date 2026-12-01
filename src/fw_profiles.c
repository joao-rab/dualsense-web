/* SPDX-License-Identifier: GPL-3.0-or-later */

#include "fw_profiles.h"

static const FwProfile fw_profiles[] = {
    /* fw_min  fw_max  label    verif  ssize axis conn ts   ext  scan        ReadState Read    StateExt ReadExt ForTracker */
    { 0x1200, 0x1200, "12.00", true,  120,  4,   76,  80,  128, 0x600000, { 0x2a60,  0x2a70, 0x2a80,  0x2a90, 0x3030 } },
    /* add new firmware profiles here using the entry at the end of the report */
};

/* 12.00 defaults for firmware without a profile, with no guarantee */
static const FwProfile fw_generic = {
    0x0000, 0xffff, "generic", false, 120, 4, 76, 80, 128, 0x600000, { 0, 0, 0, 0, 0 }
};

const FwProfile *fw_profile_for(uint16_t fw)
{
    for (unsigned i = 0; i < sizeof(fw_profiles) / sizeof(fw_profiles[0]); ++i) {
        if (fw >= fw_profiles[i].fw_min && fw <= fw_profiles[i].fw_max) {
            return &fw_profiles[i];
        }
    }
    return &fw_generic;
}
