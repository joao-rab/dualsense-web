/* SPDX-License-Identifier: GPL-3.0-or-later */

#ifndef DUALSENSE_PS5_PLATFORM_H
#define DUALSENSE_PS5_PLATFORM_H

#include "fw_profiles.h"

#include <stddef.h>
#include <sys/time.h>
#include <sys/types.h>

extern const char *const pad_reader_names[RD_COUNT];

uint64_t ps5_clock_ms(void);
void ps5_sleep(unsigned int microseconds);
uint32_t ps5_firmware_version(void);
void ps5_set_payload_name(const char *name);
void ps5_notify(const char *message);
pid_t ps5_find_process(const char *name, pid_t skip, struct timeval *started);
int ps5_read_process(pid_t pid, uintptr_t address, void *buffer, size_t size);
size_t ps5_text_size(pid_t pid, uintptr_t base);

#endif
