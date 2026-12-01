/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Includes code and filter byte sequences corresponding to
 * Iziman127/ps5-dualsense-deadzone, adapted for DualSense Web.
 * Modified 2026-12-01. See THIRD_PARTY_NOTICES.md for attribution.
 */

#include "ps5_deadzone.h"

#include "ps5_platform.h"

#include <stdlib.h>
#include <string.h>

#include <sys/sysctl.h>
#include <sys/user.h>

#include <ps5/kernel.h>

/*
 * In-game circular deadzone.
 *
 * Each game runs in its own process with its own copy of libScePad, so hooking
 * the home screen never affects games. Games read the sticks through
 * scePadReadState, scePadRead, scePadReadStateExt and scePadReadExt. On 12.00
 * these are small thunks ("optional prefix; e9 rel32") that jump to an internal
 * reader.
 *
 * ps5_deadzone_prepare() (read-only) resolves those thunks in the game process
 * and finds a code cave (the largest run of zero bytes) in the executable
 * mapping of the game's libScePad, close enough for a rel32 jump.
 * ps5_deadzone_apply() writes the stub into the cave and redirects each thunk by
 * rewriting the displacement of its e9 jump. Every write is read back and
 * compared; any failure rolls back the thunks already changed.
 *
 * The stub has five 32-byte entries (cave+0x00, +0x20, ... +0x80):
 *   push r13; mov r13d,<mode>; movabs rax,<internal reader>; jmp common
 * where mode = (stride << 1) | batch. "common" calls the internal reader (not
 * the thunk, to avoid recursion), keeps its return value, and for each returned
 * sample with connected == 1 centers (128,128) every stick with x^2 + y^2 <= r^2.
 *
 * Constraints the stub must respect:
 *   - the cave lives in .text (r-x), so the stub never writes to it at runtime;
 *   - r13, rbx and r12 are callee-saved and are pushed before use;
 *   - three pushes keep rsp 16-byte aligned at the call into the reader;
 *   - the reader's return value (eax) is returned unchanged.
 * The bytes below were assembled with GNU as and verified in an emulator with
 * the cave mapped r-x.
 */
#define DZ_BLOB_LEN    320
#define DZ_ENTRY_SIZE  0x20   /* size of each stub entry */
#define DZ_ENTRY_MODE  4      /* imm32 for mov r13d,<mode> in the entry */
#define DZ_ENTRY_INT   10     /* imm64 for movabs rax,<internal> in the entry */
#define DZ_OFF_LTHR    0xf7   /* left threshold (int32 immediate for cmp) */
#define DZ_OFF_RTHR    0x121  /* right threshold (int32 immediate for cmp) */

static const unsigned char dz_blob_template[DZ_BLOB_LEN] = {
    0x41,0x55,0x41,0xbd,0x44,0x33,0x22,0x11,0x48,0xb8,0x88,0x77,0x66,0x55,0x44,0x33,
    0x22,0x11,0xe9,0x89,0x00,0x00,0x00,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,
    0x41,0x55,0x41,0xbd,0x44,0x33,0x22,0x11,0x48,0xb8,0x88,0x77,0x66,0x55,0x44,0x33,
    0x22,0x11,0xeb,0x6c,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,
    0x41,0x55,0x41,0xbd,0x44,0x33,0x22,0x11,0x48,0xb8,0x88,0x77,0x66,0x55,0x44,0x33,
    0x22,0x11,0xeb,0x4c,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,
    0x41,0x55,0x41,0xbd,0x44,0x33,0x22,0x11,0x48,0xb8,0x88,0x77,0x66,0x55,0x44,0x33,
    0x22,0x11,0xeb,0x2c,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,
    0x41,0x55,0x41,0xbd,0x44,0x33,0x22,0x11,0x48,0xb8,0x88,0x77,0x66,0x55,0x44,0x33,
    0x22,0x11,0xeb,0x0c,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,
    0x53,0x41,0x54,0x48,0x89,0xf3,0x41,0x89,0xd4,0xff,0xd0,0x50,0x41,0xf7,0xc5,0x01,
    0x00,0x00,0x00,0x75,0x0b,0x85,0xc0,0x78,0x7e,0xb9,0x01,0x00,0x00,0x00,0xeb,0x10,
    0x85,0xc0,0x7e,0x73,0x44,0x39,0xe0,0x7f,0x6e,0x83,0xf8,0x40,0x7f,0x69,0x89,0xc1,
    0x41,0xd1,0xed,0x80,0x7b,0x4c,0x01,0x75,0x54,0x0f,0xb6,0x53,0x04,0x0f,0xb6,0x7b,
    0x05,0x81,0xea,0x80,0x00,0x00,0x00,0x81,0xef,0x80,0x00,0x00,0x00,0x0f,0xaf,0xd2,
    0x0f,0xaf,0xff,0x01,0xfa,0x81,0xfa,0xff,0xff,0xff,0x7f,0x7f,0x06,0x66,0xc7,0x43,
    0x04,0x80,0x80,0x0f,0xb6,0x53,0x06,0x0f,0xb6,0x7b,0x07,0x81,0xea,0x80,0x00,0x00,
    0x00,0x81,0xef,0x80,0x00,0x00,0x00,0x0f,0xaf,0xd2,0x0f,0xaf,0xff,0x01,0xfa,0x81,
    0xfa,0xff,0xff,0xff,0x7f,0x7f,0x06,0x66,0xc7,0x43,0x06,0x80,0x80,0x49,0x63,0xc5,
    0x48,0x01,0xc3,0xff,0xc9,0x75,0x9c,0x58,0x41,0x5c,0x5b,0x41,0x5d,0xc3,0x00,0x00
};

/* Readers to hook and their modes (stride << 1 | batch). On 12.00:
 *   ReadState    single 120 -> 240
 *   Read         batch  120 -> 241
 *   ReadStateExt single 128 -> 256
 *   ReadExt      batch  128 -> 257 */
static const int want_idx[4]  = {RD_READ_STATE, RD_READ, RD_READ_STATE_EXT, RD_READ_EXT};
static const int want_batch[4] = {0, 1, 0, 1};
/* The profile supplies the stride: ReadState/Read use sample_size, the Ext
 * variants use ext_stride. */
static int want_mode(const FwProfile *profile, int w)
{
    int stride = (w >= 2) ? profile->ext_stride : profile->sample_size;
    return (stride << 1) | want_batch[w];
}

/* stub bytes that depend on the sample layout (disp8 in [rbx+X]) */
#define DZ_DISP_CONNECTED 0xd5                      /* cmp byte [rbx+connected],1 */
static const uint16_t dz_disp_axis[6]   = { 0xdc, 0xe0, 0x100, 0x106, 0x10a, 0x12a };
static const uint8_t  dz_disp_axis_k[6] = { 0,    1,    0,     2,     3,     2     }; /* LX LY LX RX RY RX */

/* Adjusts the stub to the profile layout. Returns -1 if disp8 is too small. */
static int dz_patch_layout(const FwProfile *profile, unsigned char *blob)
{
    if (profile->connected_off > 127 || profile->axis_off + 3 > 127) {
        return -1;
    }
    blob[DZ_DISP_CONNECTED] = profile->connected_off;
    for (int i = 0; i < 6; ++i) {
        blob[dz_disp_axis[i]] = (unsigned char)(profile->axis_off + dz_disp_axis_k[i]);
    }
    return 0;
}

/* ---- verified writes to the target process ---------------------------- */
/* Writes the bytes and reads them back. Returns 0 if they match byte for byte.
 * kernel_proc_copyin can write to executable pages through the DMAP. */
static int hook_write_verify(pid_t pid, uintptr_t addr, const void *buf, size_t len)
{
    unsigned char chk[DZ_BLOB_LEN];
    if (len > sizeof(chk)) {
        return -1;
    }
    if (kernel_proc_copyin(pid, buf, (intptr_t)addr, len)) {
        return -1;
    }
    if (ps5_read_process(pid, addr, chk, len)) {
        return -1;
    }
    return memcmp(chk, buf, len) ? -1 : 0;
}

int ps5_deadzone_apply(Ps5Deadzone *deadzone, pid_t pid, const FwProfile *profile, AppLog *log,
                       int rl, int rr)
{
    if (!deadzone->diagnostics.ready || pid <= 0) {
        return -1;
    }
    rl = rl < 0 ? 0 : (rl > 127 ? 127 : rl);
    rr = rr < 0 ? 0 : (rr > 127 ? 127 : rr);
    const int32_t lt = rl ? rl * rl : -1, rt = rr ? rr * rr : -1;

    if (deadzone->diagnostics.applied) {
        /* if already active, update only the thresholds in the cave */
        if (hook_write_verify(pid, deadzone->diagnostics.cave + DZ_OFF_LTHR, &lt, sizeof(lt)) ||
            hook_write_verify(pid, deadzone->diagnostics.cave + DZ_OFF_RTHR, &rt, sizeof(rt))) {
            app_log_event(log, L_DZ_THR_FAIL);
            return -1;
        }
        deadzone->radius[0] = rl; deadzone->radius[1] = rr;
        app_log_event(log, L_DZ_THR_OK, rl, rr);
        return 0;
    }

    /* build the stub with thresholds, internal readers, and modes for the entries in use */
    unsigned char blob[DZ_BLOB_LEN];
    memcpy(blob, dz_blob_template, DZ_BLOB_LEN);
    if (dz_patch_layout(profile, blob)) {
        app_log_event(log, L_FW_LAYOUT_BAD);
        return -1;
    }
    memcpy(blob + DZ_OFF_LTHR, &lt, sizeof(lt));
    memcpy(blob + DZ_OFF_RTHR, &rt, sizeof(rt));
    for (int i = 0; i < deadzone->hook_fn_n; ++i) {
        memcpy(blob + i * DZ_ENTRY_SIZE + DZ_ENTRY_INT, &deadzone->hook_fn_internal[i], 8);
        int32_t mode = deadzone->hook_fn_mode[i];
        memcpy(blob + i * DZ_ENTRY_SIZE + DZ_ENTRY_MODE, &mode, 4);
    }
    if (hook_write_verify(pid, deadzone->diagnostics.cave, blob, DZ_BLOB_LEN)) {
        app_log_event(log, L_DZ_STUB_FAIL);
        return -1;
    }
    /* redirect each thunk to its stub entry by rewriting the e9 displacement */
    int done = 0;
    for (int i = 0; i < deadzone->hook_fn_n; ++i) {
        uintptr_t stub_entry = deadzone->diagnostics.cave + (uintptr_t)i * DZ_ENTRY_SIZE;
        uintptr_t jmp_ip = deadzone->hook_fn_entry[i] + (uintptr_t)deadzone->hook_fn_jmpoff[i];
        int64_t rel = (int64_t)stub_entry - (int64_t)(jmp_ip + 5);
        if (rel < INT32_MIN || rel > INT32_MAX) {
            app_log_event(log, L_DZ_RANGE, i);
            for (int j = 0; j < done; ++j) {
                kernel_proc_copyin(pid, deadzone->hook_fn_saved[j], (intptr_t)deadzone->hook_fn_entry[j], 16);
            }
            return -1;
        }
        int32_t rel32 = (int32_t)rel;
        if (hook_write_verify(pid, jmp_ip + 1, &rel32, sizeof(rel32))) {
            app_log_event(log, L_DZ_HOOK_FAIL, i);
            for (int j = 0; j < done; ++j) {
                kernel_proc_copyin(pid, deadzone->hook_fn_saved[j], (intptr_t)deadzone->hook_fn_entry[j], 16);
            }
            return -1;
        }
        ++done;
    }
    deadzone->diagnostics.applied = 1; deadzone->radius[0] = rl; deadzone->radius[1] = rr;
    app_log_event(log, L_DZ_APPLIED, rl, rr, deadzone->hook_fn_n);
    return 0;
}

int ps5_deadzone_disable(Ps5Deadzone *deadzone, pid_t pid, AppLog *log)
{
    if (!deadzone->diagnostics.applied) {
        return 0;
    }
    int fail = 0;
    for (int i = 0; i < deadzone->hook_fn_n; ++i) {
        if (hook_write_verify(pid, deadzone->hook_fn_entry[i], deadzone->hook_fn_saved[i], 16)) {
            fail = 1;
        }
    }
    deadzone->diagnostics.applied = 0;
    app_log_event(log, fail ? L_DZ_OFF_WARN : L_DZ_OFF);
    return fail ? -1 : 0;
}

void ps5_deadzone_reset(Ps5Deadzone *deadzone)
{
    deadzone->diagnostics.ready = 0;
    deadzone->diagnostics.applied = 0;
    deadzone->hook_fn_n = 0;
    deadzone->diagnostics.base = 0;
    deadzone->diagnostics.cave = 0;
    deadzone->diagnostics.cave_length = 0;
}

/* Finds the reader thunks and a cave in the game's libScePad.
 * This is a read-only operation. */
void ps5_deadzone_prepare(Ps5Deadzone *deadzone, pid_t pid, const FwProfile *profile, AppLog *log)
{
    uint32_t module = 0;
    if (kernel_dynlib_handle(pid, "libScePad.sprx", &module) || !module) {
        app_log_event(log, L_GAME_NO_LIB, (int)pid);
        return;
    }
    deadzone->diagnostics.base = (uintptr_t)kernel_dynlib_mapbase_addr(pid, module);
    if (!deadzone->diagnostics.base) {
        app_log_event(log, L_GAME_NO_BASE);
        return;
    }
    const uintptr_t pad = deadzone->diagnostics.base;
    app_log_event(log, L_GAME_HEADER);
    app_log_event(log, L_GAME_PID, (int)pid, (unsigned long)pad);

    deadzone->hook_fn_n = 0;
    for (int w = 0; w < 4; ++w) {
        int idx = want_idx[w];
        uintptr_t f = (uintptr_t)kernel_dynlib_dlsym(pid, module, pad_reader_names[idx]);
        if (!f) {
            continue;
        }
        if (profile->expect_off[idx] && f - pad != profile->expect_off[idx]) {
            app_log_event(log, L_FW_OFFSET_DIFF, pad_reader_names[idx], (unsigned long)(f - pad),
                      (unsigned long)profile->expect_off[idx]);
        }
        unsigned char code[16];
        if (ps5_read_process(pid, f, code, sizeof(code))) {
            continue;
        }
        int jmpoff = -1;
        for (int j = 0; j < 11; ++j) {
            if (code[j] == 0xe9) { jmpoff = j; break; }
        }
        if (jmpoff < 0) {
            app_log_event(log, L_GAME_NOT_THUNK,
                      pad_reader_names[idx], code[0], code[1], code[2], code[3]);
            continue;
        }
        int32_t rel;
        memcpy(&rel, code + jmpoff + 1, 4);
        uintptr_t internal = f + (uintptr_t)jmpoff + 5 + (uintptr_t)(int64_t)rel;
        /* If a previous instance was force-stopped with the hook active, for
         * example from the payload manager, the jump still points to its stub.
         * Reusing that target could make the new stub call the old one or itself.
         * Recognize the stub entry ("push r13; mov r13d,imm; movabs rax,imm")
         * and recover the internal reader and the original bytes. */
        unsigned char ent[18];
        if (!ps5_read_process(pid, internal, ent, sizeof(ent)) &&
            ent[0] == 0x41 && ent[1] == 0x55 && ent[2] == 0x41 && ent[3] == 0xbd &&
            ent[8] == 0x48 && ent[9] == 0xb8) {
            uint64_t orig;
            memcpy(&orig, ent + 10, 8);
            int64_t orig_rel = (int64_t)orig - (int64_t)(f + (uintptr_t)jmpoff + 5);
            if (orig <= pad || orig - pad > 0x200000 || orig_rel < INT32_MIN || orig_rel > INT32_MAX) {
                app_log_event(log, L_GAME_UNKNOWN_STUB, pad_reader_names[idx]);
                continue;
            }
            int32_t r32 = (int32_t)orig_rel;
            memcpy(code + jmpoff + 1, &r32, 4);   /* original bytes for restoration */
            internal = (uintptr_t)orig;
            app_log_event(log, L_GAME_RECOVERED,
                      pad_reader_names[idx]);
        }
        if (internal <= pad || internal - pad > 0x200000) {
            continue;
        }
        if (deadzone->hook_fn_n < MAX_HOOK_FN) {
            deadzone->hook_fn_entry[deadzone->hook_fn_n] = f;
            deadzone->hook_fn_internal[deadzone->hook_fn_n] = internal;
            deadzone->hook_fn_jmpoff[deadzone->hook_fn_n] = jmpoff;
            deadzone->hook_fn_mode[deadzone->hook_fn_n] = want_mode(profile, w);
            memcpy(deadzone->hook_fn_saved[deadzone->hook_fn_n], code, 16);
            app_log_event(log, L_GAME_THUNK,
                      pad_reader_names[idx], (unsigned long)f, jmpoff,
                      (unsigned long)internal, want_mode(profile, w));
            ++deadzone->hook_fn_n;
        }
    }

    /* The cave is the largest run of zeros in the game's executable libScePad
     * mapping starting at the module base. It is close enough to the thunks for rel32. */
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_VMMAP, pid};
    size_t size = 0;
    if (sysctl(mib, 4, NULL, &size, NULL, 0) || !size || size > 16 * 1024 * 1024) {
        app_log_event(log, L_GAME_NO_MAP);
        return;
    }
    size += size / 4;
    char *maps = malloc(size);
    unsigned char *page = malloc(0x10000);
    if (!maps || !page) {
        free(maps); free(page);
        return;
    }
    int failed = sysctl(mib, 4, maps, &size, NULL, 0);
    uintptr_t cave_start = 0, run_start = 0;
    size_t cave_len = 0;
    for (char *p = maps; !failed && p + sizeof(int) <= maps + size;) {
        struct kinfo_vmentry *vm = (void *)p;
        if (vm->kve_structsize < (int)offsetof(struct kinfo_vmentry, kve_path) ||
            (size_t)vm->kve_structsize > (size_t)(maps + size - p)) {
            break;
        }
        p += vm->kve_structsize;
        uintptr_t a = (uintptr_t)vm->kve_start, b = (uintptr_t)vm->kve_end;
        if (b <= a) {
            continue;
        }
        if ((vm->kve_protection & KVME_PROT_EXEC) && a == pad && b <= pad + 16 * 1024 * 1024) {
            run_start = 0;
            for (uintptr_t x = a; x < b; x += 0x10000) {
                size_t bytes = b - x < 0x10000 ? b - x : 0x10000;
                if (ps5_read_process(pid, x, page, bytes)) { run_start = 0; continue; }
                for (size_t pos = 0; pos < bytes; ++pos) {
                    if (page[pos]) { run_start = 0; continue; }
                    if (!run_start) { run_start = x + pos; }
                    if ((size_t)(x + pos + 1 - run_start) > cave_len) {
                        cave_len = x + pos + 1 - run_start;
                        cave_start = run_start;
                    }
                }
            }
        }
    }
    free(maps); free(page);

    deadzone->diagnostics.ready = 0;
    if (deadzone->hook_fn_n > 0 && cave_len) {
        uintptr_t cave = (cave_start + 31) & ~(uintptr_t)31;
        if (cave >= cave_start && cave + DZ_BLOB_LEN + 32 <= cave_start + cave_len) {
            deadzone->diagnostics.cave = cave;
            deadzone->diagnostics.cave_length = cave_len;
            deadzone->diagnostics.ready = 1;
        }
    }
    if (deadzone->diagnostics.ready) {
        app_log_event(log, L_GAME_READY,
                  deadzone->hook_fn_n, (unsigned long)deadzone->diagnostics.cave, (unsigned long)cave_len);
    } else {
        app_log_event(log, L_GAME_NOT_READY,
                  deadzone->hook_fn_n, (unsigned long)cave_len);
    }
}
