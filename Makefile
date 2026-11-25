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

.PHONY: all test test-m1 clean

all: test

$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/test_milestone1: $(CORE_SRCS) tests/test_milestone1.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

test-m1: $(BUILD_DIR)/test_milestone1
	./$(BUILD_DIR)/test_milestone1

test: test-m1

clean:
	rm -rf $(BUILD_DIR)
