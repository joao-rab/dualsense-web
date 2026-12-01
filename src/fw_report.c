/* SPDX-License-Identifier: GPL-3.0-or-later */

#include "fw_report.h"

#include "ps5_platform.h"
#include "text_buffer.h"

#include <string.h>

#include <ps5/kernel.h>

/* Reports five readers for a process. Stores offsets in off[] (0 if missing). */
static void report_readers(TextBuffer *out, const FwProfile *profile, pid_t pid, uintptr_t base, uint32_t off[RD_COUNT])
{
    uint32_t module = 0;
    if (kernel_dynlib_handle(pid, "libScePad.sprx", &module) || !module) {
        text_buffer_append(out, "  (libScePad handle unavailable)\n");
        return;
    }
    for (int i = 0; i < RD_COUNT; ++i) {
        off[i] = 0;
        uintptr_t f = (uintptr_t)kernel_dynlib_dlsym(pid, module, pad_reader_names[i]);
        if (!f) {
            text_buffer_append(out, "  %-22s (symbol not found)\n", pad_reader_names[i]);
            continue;
        }
        off[i] = (uint32_t)(f - base);
        unsigned char code[16];
        text_buffer_append(out, "  %-22s +0x%05lx ", pad_reader_names[i], (unsigned long)(f - base));
        if (ps5_read_process(pid, f, code, sizeof(code))) {
            text_buffer_append(out, " (unreadable)\n");
            continue;
        }
        for (int j = 0; j < 16; ++j) {
            text_buffer_append(out, " %02x", code[j]);
        }
        int jmp = -1;
        for (int j = 0; j < 11; ++j) {
            if (code[j] == 0xe9) { jmp = j; break; }
        }
        if (jmp >= 0) {
            int32_t rel;
            memcpy(&rel, code + jmp + 1, 4);
            uintptr_t target = f + (uintptr_t)jmp + 5 + (uintptr_t)(int64_t)rel;
            text_buffer_append(out, "  thunk jmp@%d -> +0x%05lx", jmp, (unsigned long)(target - base));
        } else {
            text_buffer_append(out, "  not a thunk");
        }
        if (profile->expect_off[i]) {
            text_buffer_append(out, "  [profile +0x%05lx %s]", (unsigned long)profile->expect_off[i],
                        profile->expect_off[i] == off[i] ? "OK" : "DIFFERENT");
        }
        text_buffer_append(out, "\n");
    }
}

size_t fw_report_build(char *buffer, size_t capacity, const FirmwareInfo *firmware,
                       const PadDiagnostics *shell, pid_t game_pid,
                       const DeadzoneDiagnostics *game, const char *app_version)
{
    const FwProfile *profile = firmware->profile;
    TextBuffer out = { .data = buffer, .capacity = capacity };
    uint32_t off[RD_COUNT] = {0}, game_off[RD_COUNT] = {0};

    text_buffer_append(&out, "DualSense Web %s - firmware report\n", app_version);
    text_buffer_append(&out, "firmware: %s (raw 0x%08lx)\n", firmware->text, (unsigned long)firmware->raw);
    text_buffer_append(&out, "profile:  %s (%s)\n", profile->label, profile->verified ? "verified" : "NOT verified");
    text_buffer_append(&out, "values:   sample_size=%u axis_off=%u connected_off=%u timestamp_off=%u "
                "ext_stride=%u scan_window=0x%lx\n\n",
                profile->sample_size, profile->axis_off, profile->connected_off, profile->timestamp_off,
                profile->ext_stride, (unsigned long)profile->scan_window);

    /* SceShellUI is available even with no game open. */
    if (shell->pid > 0 && shell->base) {
        text_buffer_append(&out, "[shell] SceShellUI pid %d, libScePad base 0x%lx, text 0x%lx bytes\n",
                    (int)shell->pid, (unsigned long)shell->base,
                    (unsigned long)ps5_text_size(shell->pid, shell->base));
        report_readers(&out, profile, shell->pid, shell->base, off);
        if (shell->sample_address) {
            unsigned char a[PAD_MAX_SAMPLE], b[PAD_MAX_SAMPLE];
            size_t n = profile->sample_size + 8 <= PAD_MAX_SAMPLE ? profile->sample_size + 8u : PAD_MAX_SAMPLE;
            text_buffer_append(&out, "[shell] live sample at libScePad+0x%lx (locked by movement)\n",
                        (unsigned long)(shell->sample_address - shell->base));
            if (!ps5_read_process(shell->pid, shell->sample_address, a, n)) {
                ps5_sleep(30000);
                int ok_b = !ps5_read_process(shell->pid, shell->sample_address, b, n);
                for (size_t i = 0; i < n; i += 16) {
                    text_buffer_append(&out, "  %03lx:", (unsigned long)i);
                    for (size_t j = i; j < i + 16 && j < n; ++j) {
                        text_buffer_append(&out, " %02x", a[j]);
                    }
                    text_buffer_append(&out, "\n");
                }
                uint64_t t1, t2 = 0;
                memcpy(&t1, a + profile->timestamp_off, 8);
                if (ok_b) memcpy(&t2, b + profile->timestamp_off, 8);
                text_buffer_append(&out, "  check: connected@%u=%u, timestamp@%u advancing=%s, "
                            "axes@%u = %u %u %u %u\n",
                            profile->connected_off, a[profile->connected_off], profile->timestamp_off,
                            ok_b && t2 > t1 ? "yes" : "no", profile->axis_off,
                            a[profile->axis_off], a[profile->axis_off + 1], a[profile->axis_off + 2], a[profile->axis_off + 3]);
            }
        } else {
            text_buffer_append(&out, "[shell] live sample not locked yet: move both sticks and generate again\n");
        }
    } else {
        text_buffer_append(&out, "[shell] SceShellUI/libScePad not located yet\n");
    }

    /* game process (optional) */
    text_buffer_append(&out, "\n");
    if (game_pid > 0 && game->base) {
        text_buffer_append(&out, "[game] eboot.bin pid %d, libScePad base 0x%lx, text 0x%lx bytes\n",
                    (int)game_pid, (unsigned long)game->base,
                    (unsigned long)ps5_text_size(game_pid, game->base));
        report_readers(&out, profile, game_pid, game->base, game_off);
        if (game->cave) {
            text_buffer_append(&out, "[game] cave at libScePad+0x%lx (%lu bytes)%s\n",
                        (unsigned long)(game->cave - game->base), (unsigned long)game->cave_length,
                        game->applied ? ", hook ACTIVE" : "");
        }
    } else {
        text_buffer_append(&out, "[game] no game open (optional: open a game and generate again)\n");
    }

    /* line for src/fw_profiles.c using game offsets when available, then shell offsets */
    const uint32_t *o = game_off[RD_READ_STATE] ? game_off : off;
    text_buffer_append(&out, "\nprofile line for src/fw_profiles.c (set verified=true after testing in a game):\n");
    text_buffer_append(&out, "    { 0x%04x, 0x%04x, \"%s\", false, %u, %u, %u, %u, %u, 0x%lx, "
                "{ 0x%lx, 0x%lx, 0x%lx, 0x%lx, 0x%lx } },\n",
                firmware->version, firmware->version, firmware->text, profile->sample_size, profile->axis_off,
                profile->connected_off, profile->timestamp_off, profile->ext_stride, (unsigned long)profile->scan_window,
                (unsigned long)o[0], (unsigned long)o[1], (unsigned long)o[2],
                (unsigned long)o[3], (unsigned long)o[4]);
    return out.overflow ? 0 : out.used;
}
