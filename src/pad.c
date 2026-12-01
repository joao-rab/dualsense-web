/* SPDX-License-Identifier: GPL-3.0-or-later */

#include "pad.h"

#include "ps5_platform.h"

#include <string.h>

#include <ps5/kernel.h>

enum {
    SCAN_BLOCK = 0x4000, MOVE_SPAN = 25, MOTION_WINDOW_MS = 3000,
    DISCOVERY_MS = 1500, STALE_MS = 2000
};

/*
 * A standalone ELF running in the background cannot get a pad handle. SceShellUI
 * owns the controller and scePadOpen returns 0x809b0081 (ALREADY_OPENED).
 * We read the 120-byte sample that SceShellUI receives from the DualSense
 * directly from its process memory via kernel_proc_copyout.
 *
 * Sample layout (same as SDL's PS5 backend, 120-byte ScePadData):
 *   +0  buttons (uint32)
 *   +4  LX, +5 LY, +6 RX, +7 RY
 *   +8  L2, +9 R2
 *   +76 connected (==1)
 *   +80 timestamp (monotonic uint64)
 *
 * The location varies by firmware. SceShellUI also keeps a decoy handle with
 * neutral samples and an advancing timestamp. Discovery scans libScePad for
 * the sample signature, filters for slots with advancing timestamps, and locks
 * onto the slot whose axes change while the user moves the analog sticks.
 * Only the real controller changes bytes +4..+7 during this window.
 * The decoy and false positives stay still.
 */

static int read_remote(const Pad *pad, uintptr_t addr, void *buf, size_t size)
{
    return ps5_read_process(pad->diagnostics.pid, addr, buf, size);
}

static void update_status(Pad *pad, PadStatus status, int message_id)
{
    if (pad->snapshot.status != status) {
        pad->snapshot.status = status;
        app_log_event(pad->log, message_id);
    }
}

static bool locate_shell(Pad *pad)
{
    pad->diagnostics.pid = ps5_find_process("SceShellUI", -1, NULL);
    if (pad->diagnostics.pid <= 0) {
        update_status(pad, PAD_NO_SHELL, L_NO_SHELL);
        return false;
    }
    uint32_t module = 0;
    if (kernel_dynlib_handle(pad->diagnostics.pid, "libScePad.sprx", &module) || !module) {
        update_status(pad, PAD_NO_LIBRARY, L_NO_LIB);
        pad->diagnostics.pid = -1;
        return false;
    }
    pad->diagnostics.base = (uintptr_t)kernel_dynlib_mapbase_addr(pad->diagnostics.pid, module);
    if (!pad->diagnostics.base) {
        update_status(pad, PAD_NO_LIBRARY, L_NO_LIB_BASE);
        pad->diagnostics.pid = -1;
        return false;
    }
    app_log_event(pad->log, L_SHELL, (int)pad->diagnostics.pid, (unsigned long)pad->diagnostics.base);
    return true;
}

/* structural signature of a plausible pad sample */
static bool looks_like_sample(const Pad *pad, const unsigned char *s)
{
    if (s[pad->profile->connected_off] != 1) {
        return false;
    }
    if (s[pad->profile->connected_off + 1] || s[pad->profile->connected_off + 2] || s[pad->profile->connected_off + 3]) { /* padding after connected */
        return false;
    }
    uint64_t ts;
    memcpy(&ts, s + pad->profile->timestamp_off, sizeof(ts));
    if (ts == 0) {
        return false;
    }
    /* A connected controller never reports 0,0,0,0 on the four axes.
     * Discard counters and unrelated data early in the scan. */
    for (int i = 0; i < PAD_AXES; ++i) {
        if (s[pad->profile->axis_off + i] < 24 || s[pad->profile->axis_off + i] > 232) {
            return false;
        }
    }
    return true;
}

/*
 * Phase 1 (briefly blocking) scans libScePad and filters for slots whose
 * timestamps advance over a short interval. It builds the list of candidates
 * for the motion phase and returns the number of candidates.
 */
static int collect_survivors(Pad *pad)
{
    static unsigned char block[SCAN_BLOCK];
    uintptr_t cand[256];
    uint64_t cand_ts[256];
    int found = 0;

    for (uintptr_t off = 0; off + pad->profile->sample_size <= pad->profile->scan_window && found < 256;
         off += SCAN_BLOCK - pad->profile->sample_size) {
        size_t want = SCAN_BLOCK;
        if (off + want > pad->profile->scan_window) {
            want = pad->profile->scan_window - off;
        }
        if (read_remote(pad, pad->diagnostics.base + off, block, want)) {
            continue;
        }
        for (size_t pos = 0; pos + pad->profile->sample_size <= want && found < 256; pos += 4) {
            if (looks_like_sample(pad, block + pos)) {
                uint64_t ts;
                memcpy(&ts, block + pos + pad->profile->timestamp_off, sizeof(ts));
                cand[found] = pad->diagnostics.base + off + pos;
                cand_ts[found] = ts;
                ++found;
            }
        }
    }
    if (!found) {
        return 0;
    }

    ps5_sleep(90000);

    pad->candidate_count = 0;
    for (int i = 0; i < found && pad->candidate_count < PAD_MAX_CANDIDATES; ++i) {
        unsigned char s[PAD_MAX_SAMPLE];
        if (read_remote(pad, cand[i], s, sizeof(s)) || s[pad->profile->connected_off] != 1) {
            continue;
        }
        uint64_t ts;
        memcpy(&ts, s + pad->profile->timestamp_off, sizeof(ts));
        if (ts <= cand_ts[i]) {
            continue; /* skip decoys and unrelated data without an advancing timestamp */
        }
        PadCandidate *sv = &pad->candidates[pad->candidate_count++];
        sv->addr = cand[i];
        sv->ts = ts;
        sv->advanced = true;
        for (int a = 0; a < PAD_AXES; ++a) {
            sv->min[a] = sv->max[a] = s[pad->profile->axis_off + a];
        }
    }
    return pad->candidate_count;
}

/* Phase 2 updates axis minima and maxima once per loop iteration. */
static void motion_tick(Pad *pad)
{
    for (int i = 0; i < pad->candidate_count; ++i) {
        PadCandidate *sv = &pad->candidates[i];
        unsigned char s[PAD_MAX_SAMPLE];
        if (read_remote(pad, sv->addr, s, sizeof(s)) || s[pad->profile->connected_off] != 1) {
            sv->advanced = false;
            continue;
        }
        uint64_t ts;
        memcpy(&ts, s + pad->profile->timestamp_off, sizeof(ts));
        if (ts != sv->ts) {
            sv->ts = ts;
        }
        for (int a = 0; a < PAD_AXES; ++a) {
            uint8_t v = s[pad->profile->axis_off + a];
            if (v < sv->min[a]) sv->min[a] = v;
            if (v > sv->max[a]) sv->max[a] = v;
        }
    }
}

/* Chooses the candidate with the most axis variation and locks it if it passes the threshold. */
static bool motion_lock(Pad *pad)
{
    int best = -1, best_span = 0;
    for (int i = 0; i < pad->candidate_count; ++i) {
        PadCandidate *sv = &pad->candidates[i];
        if (!sv->advanced) {
            continue;
        }
        int span = 0;
        for (int a = 0; a < PAD_AXES; ++a) {
            span += sv->max[a] - sv->min[a];
        }
        if (span > best_span) {
            best_span = span;
            best = i;
        }
    }
    if (best < 0 || best_span < MOVE_SPAN) {
        return false;
    }
    pad->diagnostics.sample_address = pad->candidates[best].addr;
    pad->last_change = ps5_clock_ms();
    pad->last_timestamp = pad->candidates[best].ts;
    app_log_event(pad->log, L_PAD_FOUND,
              (unsigned long)pad->diagnostics.sample_address, (unsigned long)(pad->diagnostics.sample_address - pad->diagnostics.base), best_span);
    pad->candidate_count = 0;
    return true;
}

static bool read_pad(Pad *pad, uint64_t now)
{
    unsigned char s[PAD_MAX_SAMPLE];
    if (read_remote(pad, pad->diagnostics.sample_address, s, sizeof(s))) {
        update_status(pad, PAD_SEARCHING, L_READ_FAIL);
        pad->diagnostics.sample_address = 0;
        return false;
    }
    if (s[pad->profile->connected_off] != 1) {
        update_status(pad, PAD_DISCONNECTED, L_DISCONNECTED);
        return false;
    }
    memcpy(pad->snapshot.sample.axes, s + pad->profile->axis_off, sizeof(pad->snapshot.sample.axes));
    uint64_t timestamp;
    memcpy(&timestamp, s + pad->profile->timestamp_off, sizeof(timestamp));
    if (timestamp != pad->last_timestamp) {
        pad->last_timestamp = timestamp;
        pad->last_change = now;
        ++pad->snapshot.timestamp_changes;
    } else if (now - pad->last_change > STALE_MS) {
        update_status(pad, PAD_SEARCHING, L_STALE);
        pad->diagnostics.sample_address = 0;
        return false;
    }
    ++pad->snapshot.samples;
    update_status(pad, PAD_LIVE, L_LIVE);
    return true;
}

void pad_init(Pad *pad, const FwProfile *profile, AppLog *log, uint64_t now)
{
    *pad = (Pad) {
        .profile = profile,
        .log = log,
        .snapshot = { .status = PAD_NO_SHELL },
        .diagnostics = { .pid = -1 },
        .next_discovery = now,
        .next_sample = now
    };
}

bool pad_tick(Pad *pad, uint64_t now)
{
    if (pad->diagnostics.sample_address) {
        if (now >= pad->next_sample) {
            pad->next_sample = now + 8;   /* ~125 Hz keeps dashboard samples fresh */
            return read_pad(pad, now);
        }
        return false;
    }

    if (pad->candidate_count > 0) {
        motion_tick(pad);
        if (!motion_lock(pad) && now >= pad->motion_until) {
            pad->candidate_count = 0;
            pad->next_discovery = now + DISCOVERY_MS;
            update_status(pad, PAD_SEARCHING, L_NO_MOTION);
        }
    } else if (now >= pad->next_discovery) {
        pad->next_discovery = now + DISCOVERY_MS;
        if ((pad->diagnostics.pid > 0 || locate_shell(pad)) && pad->diagnostics.base) {
            if (collect_survivors(pad) > 0) {
                pad->motion_until = now + MOTION_WINDOW_MS;
                update_status(pad, PAD_SEARCHING, L_PAD_SEEN);
            } else {
                update_status(pad, PAD_SEARCHING, L_PAD_SEARCH);
            }
        }
    }
    return false;
}
