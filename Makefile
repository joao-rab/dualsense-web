# SPDX-License-Identifier: GPL-3.0-or-later

ifndef PS5_PAYLOAD_SDK
$(error Set PS5_PAYLOAD_SDK to the PS5 Payload SDK path)
endif

include $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk

TARGET  := dualsense-web.elf
CFLAGS  := -std=gnu11 -O2 -Wall -Wextra -Werror
SOURCES := $(addprefix src/,main.c app.c app_log.c calibration.c config.c fw_profiles.c fw_report.c \
           game_session.c pad.c ps5_deadzone.c ps5_platform.c text_buffer.c web.c)
HEADERS := $(wildcard src/*.h)

.PHONY: all clean
all: $(TARGET)

src/page.generated.h: src/dashboard.html src/embed.py
	python3 src/embed.py $< $@

src/i18n.h: src/gen_i18n.py
	python3 src/gen_i18n.py $@

$(TARGET): $(SOURCES) $(HEADERS) src/i18n.h src/page.generated.h
	$(CC) $(CFLAGS) -o $@ $(SOURCES)

clean:
	rm -f $(TARGET) src/page.generated.h
