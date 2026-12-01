/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Includes code corresponding to Iziman127/ps5-dualsense-deadzone,
 * adapted for DualSense Web. Modified 2026-12-01.
 * See THIRD_PARTY_NOTICES.md for attribution.
 */

#include "ps5_platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <sys/syscall.h>
#include <sys/sysctl.h>
#include <sys/user.h>

#include <ps5/kernel.h>

int sceKernelUsleep(unsigned int microseconds);
int sceKernelSendNotificationRequest(int device, void *request, size_t size, int flags);

const char *const pad_reader_names[RD_COUNT] = {
    "scePadReadState", "scePadRead", "scePadReadStateExt",
    "scePadReadExt", "scePadReadForTracker"
};

uint64_t ps5_clock_ms(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (uint64_t)now.tv_sec * 1000 + (uint64_t)now.tv_nsec / 1000000;
}

void ps5_notify(const char *message)
{
    struct {
        char reserved[45];
        char message[3075];
    } request = {0};
    snprintf(request.message, sizeof(request.message), "DualSense Web | %s", message);
    sceKernelSendNotificationRequest(0, &request, sizeof(request), 0);
}

pid_t ps5_find_process(const char *name, pid_t skip, struct timeval *st)
{
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0};
    size_t size = 0;
    if (sysctl(mib, 4, NULL, &size, NULL, 0) || !size || size > 8 * 1024 * 1024) {
        return -1;
    }
    size += size / 4;
    char *buf = malloc(size);
    if (!buf) {
        return -1;
    }
    pid_t found = -1;
    if (!sysctl(mib, 4, buf, &size, NULL, 0)) {
        for (char *p = buf; p + sizeof(struct kinfo_proc) <= buf + size;) {
            struct kinfo_proc *ki = (void *)p;
            if (ki->ki_structsize < (int)sizeof(*ki) ||
                (size_t)ki->ki_structsize > (size_t)(buf + size - p)) {
                break;
            }
            if (!strcmp(ki->ki_comm, name) && ki->ki_pid != skip) {
                found = ki->ki_pid;
                if (st) { *st = ki->ki_start; }
                break;
            }
            p += ki->ki_structsize;
        }
    }
    free(buf);
    return found;
}

int ps5_read_process(pid_t pid, uintptr_t addr, void *buf, size_t size)
{
    unsigned char *out = buf;
    while (size) {
        size_t chunk = 0x1000 - (addr & 0xfff);
        if (chunk > size) {
            chunk = size;
        }
        if (kernel_proc_copyout(pid, (intptr_t)addr, out, chunk)) {
            return -1;
        }
        addr += chunk; out += chunk; size -= chunk;
    }
    return 0;
}

size_t ps5_text_size(pid_t pid, uintptr_t base)
{
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_VMMAP, pid};
    size_t size = 0, found = 0;
    if (sysctl(mib, 4, NULL, &size, NULL, 0) || !size || size > 16 * 1024 * 1024) {
        return 0;
    }
    size += size / 4;
    char *maps = malloc(size);
    if (!maps) {
        return 0;
    }
    if (!sysctl(mib, 4, maps, &size, NULL, 0)) {
        for (char *p = maps; p + sizeof(int) <= maps + size;) {
            struct kinfo_vmentry *vm = (void *)p;
            if (vm->kve_structsize < (int)offsetof(struct kinfo_vmentry, kve_path) ||
                (size_t)vm->kve_structsize > (size_t)(maps + size - p)) {
                break;
            }
            p += vm->kve_structsize;
            if ((uintptr_t)vm->kve_start == base && (vm->kve_protection & KVME_PROT_EXEC)) {
                found = (size_t)(vm->kve_end - vm->kve_start);
                break;
            }
        }
    }
    free(maps);
    return found;
}

void ps5_sleep(unsigned int microseconds)
{
    sceKernelUsleep(microseconds);
}

uint32_t ps5_firmware_version(void)
{
    return kernel_get_fw_version();
}

void ps5_set_payload_name(const char *name)
{
    syscall(SYS_thr_set_name, -1, name);
}
