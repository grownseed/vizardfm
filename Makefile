CC      ?= gcc
AR      ?= ar
VIZARD_VERSION ?= $(shell if [ -n "$${GITHUB_REF_NAME}" ] && [ "$${GITHUB_REF_NAME#v}" != "$${GITHUB_REF_NAME}" ]; then printf '%s' "$${GITHUB_REF_NAME#v}"; elif [ -n "$${GITEA_REF_NAME}" ] && [ "$${GITEA_REF_NAME#v}" != "$${GITEA_REF_NAME}" ]; then printf '%s' "$${GITEA_REF_NAME#v}"; else v=`git -c safe.directory='*' describe --tags --abbrev=0 2>/dev/null`; printf '%s' "$${v#v}"; fi)
ifeq ($(strip $(VIZARD_VERSION)),)
  override VIZARD_VERSION := 1.0.0
endif
override VIZARD_VERSION := $(patsubst v%,%,$(strip $(VIZARD_VERSION)))
export VIZARD_VERSION
CFLAGS  := -std=c11 -Wall -Wextra -Werror -O2 -Isrc -DFM1_TARGET_HOST=1 -DFM1_VIZ_VERSION_STR=\"$(VIZARD_VERSION)\"
LDFLAGS := -lm

# JieLi AC7911B (wl82) cross-compilation toolchain settings
WL82_CC      ?= pi32v2-lto-gcc
WL82_AR      ?= pi32v2-lto-ar
WL82_SDK_DIR ?=
WL82_CFLAGS  ?= -std=c11 -Wall -Wextra -Werror -Os -Isrc -DFM1_TARGET_WL82=1 -DFM1_VIZ_VERSION_STR=\"$(VIZARD_VERSION)\"

BUILD_DIR := build
DIST_DIR  := $(BUILD_DIR)/dist

SCENE_SRCS := \
	src/viz/scenes/scene_logo.c \
	src/viz/scenes/scene_eyesy.c \
	src/viz/scenes/scene_scope.c \
	src/viz/scenes/scene_atari.c \
	src/viz/scenes/scene_lzx.c \
	src/viz/scenes/scene_dx7.c \
	src/viz/scenes/scene_horizon.c \
	src/viz/scenes/scene_zenith.c \
	src/viz/scenes/scene_talking_head.c \
	src/viz/scenes/scene_preview.c

COMMON_SRCS := \
	src/core/protocol.c \
	src/viz/palettes.c \
	src/viz/gfx.c \
	$(SCENE_SRCS) \
	src/viz/scenes.c \
	src/viz/renderer.c \
	src/viz/splash.c \
	src/ui/hw_ui.c \
	src/usb/usb_device_viz.c \
	src/drivers/st7789.c

CORE_SRCS := $(COMMON_SRCS) src/platform/host/hal_host.c

NET_SRCS := \
	src/storage/flash_store.c \
	src/viz/qr_code.c \
	src/net/wifi_manager.c \
	src/net/http_ws_server.c \
	src/net/mini_tcp.c \
	src/net/usb_ncm_net.c

M4_SRCS := \
	src/dsp/audio_fft.c \
	src/usb/midi_uart_parser.c \
	src/usb/usb_host_fm1.c \
	src/app/fm1_viz_app.c

ALL_HOST_SRCS := $(CORE_SRCS) $(NET_SRCS) $(M4_SRCS)
ALL_WL82_SRCS := $(COMMON_SRCS) $(NET_SRCS) $(M4_SRCS) src/platform/wl82/hal_wl82.c src/main.c

WL82_CHECK_OBJS := $(patsubst %.c,$(BUILD_DIR)/wl82_check/%.o,$(ALL_WL82_SRCS))
WL82_OBJS       := $(patsubst %.c,$(BUILD_DIR)/wl82/%.o,$(ALL_WL82_SRCS))

.PHONY: all bbs site emulator wl82-check firmware-wl82 firmware-fm1 dist docker-build test test-m1 test-m2 test-m3 test-m4 clean

all: bbs site emulator wl82-check test

$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR)

bbs: src/net/bbs_assets.h

src/net/bbs_assets.h: bbs/index.html $(wildcard bbs/src/*.js) $(wildcard bbs/src/scenes/*.js) docs/USER_GUIDE.md scripts/pack_bbs.py
	python3 scripts/pack_bbs.py

site: bbs
	python3 scripts/build_site.py

emulator: $(BUILD_DIR)/vizard_host

$(BUILD_DIR)/vizard_host: src/net/bbs_assets.h $(ALL_HOST_SRCS) src/main.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(ALL_HOST_SRCS) src/main.c -o $@ $(LDFLAGS)

# Compile-check all FM1_TARGET_WL82=1 sources against SDK interface stubs
$(BUILD_DIR)/wl82_check/%.o: %.c src/net/bbs_assets.h
	@mkdir -p $(dir $@)
	$(CC) -std=c11 -Wall -Wextra -Werror -Os -Isrc -Itools/wl82_sdk_stubs -DFM1_TARGET_WL82=1 -DFM1_VIZ_VERSION_STR=\"$(VIZARD_VERSION)\" -c $< -o $@

wl82-check: $(WL82_CHECK_OBJS)
	$(AR) rcs $(BUILD_DIR)/libvizard_wl82_check.a $(WL82_CHECK_OBJS)
	@echo "PASS: WL82 target compile-check ($(words $(ALL_WL82_SRCS)) translation units)"

# Real JieLi AC7911B (wl82) cross-compile target (requires pi32v2-lto-gcc & WL82_SDK_DIR)
$(BUILD_DIR)/wl82/%.o: %.c src/net/bbs_assets.h
	@mkdir -p $(dir $@)
	$(WL82_CC) $(WL82_CFLAGS) -I$(WL82_SDK_DIR)/include_lib -I$(WL82_SDK_DIR)/include_lib/system \
		-I$(WL82_SDK_DIR)/include_lib/driver/cpu/wl82 -I$(WL82_SDK_DIR)/include_lib/net/lwip_2_1_3/lwip/src/include \
		-c $< -o $@

firmware-wl82: src/net/bbs_assets.h
	@if [ -z "$(WL82_SDK_DIR)" ] || [ ! -d "$(WL82_SDK_DIR)" ]; then \
		echo "ERROR: Set WL82_SDK_DIR=/path/to/ac791n_wl82_sdk to cross-compile firmware-wl82"; \
		exit 1; \
	fi
	@command -v $(WL82_CC) >/dev/null 2>&1 || { echo "ERROR: $(WL82_CC) not found in PATH"; exit 1; }
	@$(MAKE) $(WL82_OBJS) WL82_SDK_DIR=$(WL82_SDK_DIR) WL82_CC=$(WL82_CC)
	$(WL82_AR) rcs $(BUILD_DIR)/libvizard_wl82.a $(WL82_OBJS)
	@echo "Built $(BUILD_DIR)/libvizard_wl82.a"

# Build real flashable M-VAVE FM-1 firmware (.fwsc + .bin) using JieLi pi32v2 Clang + felucca-bsp + AC79 SDK
firmware-fm1: src/net/bbs_assets.h
	python3 scripts/build_fm1_fwsc.py

# Package distributable firmware & BBS artifacts with SHA256 checksums
dist: bbs emulator wl82-check
	@rm -rf $(DIST_DIR) && mkdir -p $(DIST_DIR)
	cp $(BUILD_DIR)/bbs.html.gz $(BUILD_DIR)/bbs.html src/net/bbs_assets.h $(BUILD_DIR)/vizard_host docs/USER_GUIDE.md $(DIST_DIR)/
	@if [ -f $(BUILD_DIR)/fm1/vizard.fwsc ]; then cp $(BUILD_DIR)/fm1/vizard.fwsc $(BUILD_DIR)/fm1/vizard.bin $(DIST_DIR)/; fi
	@if [ -f $(BUILD_DIR)/fm1/fm1_install.py ]; then cp $(BUILD_DIR)/fm1/fm1_install.py $(DIST_DIR)/; fi
	@for f in $(BUILD_DIR)/fm1/LICENSE-* $(BUILD_DIR)/fm1/NOTICE-*; do [ -f "$$f" ] && cp "$$f" $(DIST_DIR)/ || true; done
	@if [ -f $(BUILD_DIR)/libvizard_wl82.a ]; then cp $(BUILD_DIR)/libvizard_wl82.a $(DIST_DIR)/; fi
	cd $(DIST_DIR) && sha256sum * > SHA256SUMS.txt
	tar -czf $(BUILD_DIR)/vizard-dist.tar.gz -C $(DIST_DIR) .
	@echo "Packaged $(BUILD_DIR)/vizard-dist.tar.gz"

# Run the exact Gitea DinD containerized build locally
docker-build:
	docker build -f docker/Dockerfile.build -t vizard-builder:local .
	docker run --rm -u $$(id -u):$$(id -g) -v "$$(pwd):/work" -w /work vizard-builder:local sh -c "make clean && make all && make dist"

$(BUILD_DIR)/test_milestone1: $(CORE_SRCS) tests/test_milestone1.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(BUILD_DIR)/test_milestone3: src/net/bbs_assets.h $(CORE_SRCS) $(NET_SRCS) tests/test_milestone3.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(CORE_SRCS) $(NET_SRCS) tests/test_milestone3.c -o $@ $(LDFLAGS)

$(BUILD_DIR)/test_milestone4: src/net/bbs_assets.h $(ALL_HOST_SRCS) tests/test_milestone4.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(ALL_HOST_SRCS) tests/test_milestone4.c -o $@ $(LDFLAGS)

test-m1: $(BUILD_DIR)/test_milestone1
	./$(BUILD_DIR)/test_milestone1

test-m2: bbs site
	node tests/test_bbs.mjs
	node tests/test_flasher.mjs

test-m3: $(BUILD_DIR)/test_milestone3
	./$(BUILD_DIR)/test_milestone3

test-m4: $(BUILD_DIR)/test_milestone4
	./$(BUILD_DIR)/test_milestone4

test: test-m1 test-m2 test-m3 test-m4

clean:
	rm -rf $(BUILD_DIR) src/net/bbs_assets.h
