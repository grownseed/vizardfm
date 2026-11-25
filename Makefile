CC      ?= gcc
CFLAGS  := -std=c11 -Wall -Wextra -Werror -O2 -Isrc -DFM1_TARGET_HOST=1
LDFLAGS := -lm

BUILD_DIR := build

CORE_SRCS := \
	src/core/protocol.c \
	src/viz/palettes.c \
	src/viz/gfx.c \
	src/viz/scenes.c \
	src/viz/renderer.c \
	src/ui/hw_ui.c \
	src/usb/usb_device_viz.c \
	src/drivers/st7789.c \
	src/platform/host/hal_host.c

NET_SRCS := \
	src/storage/flash_store.c \
	src/viz/qr_code.c \
	src/net/wifi_manager.c \
	src/net/http_ws_server.c

M4_SRCS := \
	src/dsp/audio_fft.c \
	src/usb/usb_host_fm1.c \
	src/app/fm1_viz_app.c

ALL_HOST_SRCS := $(CORE_SRCS) $(NET_SRCS) $(M4_SRCS)

.PHONY: all bbs emulator test test-m1 test-m2 test-m3 test-m4 clean

all: bbs emulator test

$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR)

bbs: src/net/bbs_assets.h

src/net/bbs_assets.h: bbs/index.html $(wildcard bbs/src/*.js) docs/USER_GUIDE.md scripts/pack_bbs.py
	python3 scripts/pack_bbs.py

emulator: $(BUILD_DIR)/fm1_viz_host

$(BUILD_DIR)/fm1_viz_host: src/net/bbs_assets.h $(ALL_HOST_SRCS) src/main.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(ALL_HOST_SRCS) src/main.c -o $@ $(LDFLAGS)

$(BUILD_DIR)/test_milestone1: $(CORE_SRCS) tests/test_milestone1.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(BUILD_DIR)/test_milestone3: src/net/bbs_assets.h $(CORE_SRCS) $(NET_SRCS) tests/test_milestone3.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(CORE_SRCS) $(NET_SRCS) tests/test_milestone3.c -o $@ $(LDFLAGS)

$(BUILD_DIR)/test_milestone4: src/net/bbs_assets.h $(ALL_HOST_SRCS) tests/test_milestone4.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(ALL_HOST_SRCS) tests/test_milestone4.c -o $@ $(LDFLAGS)

test-m1: $(BUILD_DIR)/test_milestone1
	./$(BUILD_DIR)/test_milestone1

test-m2: bbs
	node tests/test_bbs.mjs

test-m3: $(BUILD_DIR)/test_milestone3
	./$(BUILD_DIR)/test_milestone3

test-m4: $(BUILD_DIR)/test_milestone4
	./$(BUILD_DIR)/test_milestone4

test: test-m1 test-m2 test-m3 test-m4

clean:
	rm -rf $(BUILD_DIR) src/net/bbs_assets.h
