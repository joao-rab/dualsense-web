/* SPDX-License-Identifier: GPL-3.0-or-later */

/*
 * DualSense Web firmware profiles.
 *
 * The app resolves most values at runtime without hardcoded addresses.
 * It resolves libScePad functions by symbol (kernel_dynlib_dlsym), finds the
 * live sample by scanning and checking for motion, and scans for the cave.
 * The following firmware-specific assumptions are recorded in each profile:
 *   - the ScePadData sample layout (size and axis/connected/timestamp offsets)
 *   - the record size for the Ext reader variants
 *   - the libScePad scan window in SceShellUI
 *   - expected reader offsets for comparison and reporting
 *
 * To add a firmware profile:
 *   1. In the dashboard's Firmware section, click "Generate report".
 *   2. The report ends with a profile entry "{ 0xXXYY, 0xXXYY, ... }".
 *      Paste it into the table below, check the fields, and set verified = true
 *      after testing the deadzone in a game.
 *   3. Firmware without a profile uses the 12.00 defaults from fw_generic, with no guarantee.
 *
 * The version uses the 0xMMmm format (12.00 = 0x1200, 10.01 = 0x1001), as
 * returned by kernel_get_fw_version() >> 16.
 */
#ifndef DUALSENSE_FW_PROFILES_H
#define DUALSENSE_FW_PROFILES_H

#include <stdbool.h>
#include <stdint.h>

/* reader order matches pad_reader_names[] in ps5_platform.c */
enum {
    RD_READ_STATE, RD_READ, RD_READ_STATE_EXT, RD_READ_EXT, RD_READ_FOR_TRACKER,
    RD_COUNT
};

typedef struct {
    uint16_t fw_min, fw_max;   /* supported firmware range (inclusive) */
    const char *label;         /* profile name shown in the dashboard and logs */
    bool verified;             /* tested on a console running this firmware */

    /* ScePadData (controller sample) */
    uint16_t sample_size;      /* bytes per sample in ReadState/Read */
    uint8_t axis_off;          /* LX, followed by LY, RX, and RY */
    uint8_t connected_off;     /* byte == 1 when connected */
    uint8_t timestamp_off;     /* monotonic uint64 */
    uint16_t ext_stride;       /* bytes per record in ReadStateExt/ReadExt */

    /* live sample scan in the SceShellUI copy of libScePad */
    uint32_t scan_window;

    /* Expected offsets from the libScePad base (0 means unknown).
     * The app uses these values only to compare and log differences. */
    uint32_t expect_off[RD_COUNT];
} FwProfile;

typedef struct {
    uint16_t version;
    uint32_t raw;
    char text[8];
    const FwProfile *profile;
} FirmwareInfo;

/* Profile for a firmware version, or the generic 12.00-based fallback. */
const FwProfile *fw_profile_for(uint16_t fw);

#endif
