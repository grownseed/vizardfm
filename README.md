# FM-1 VIZ — M-VAVE FM-1 Visual Firmware & Browser-Based "Sister" (BBS)

Custom visual-only firmware for a dedicated **M-VAVE FM-1** unit (**FM-1 B**, JieLi AC7911B / `wl82`) paired with a self-hosted **Browser-Based "Sister" (BBS)** web application served directly from SPI flash.

> **End-User Documentation:** See [docs/USER_GUIDE.md](docs/USER_GUIDE.md) (also built into the BBS web app via the **? Guide** button, `?` hotkey, or `/docs` URL).

## Architecture Overview

```text
src/
├── core/       # Unified viz_frame_t pipeline, 48B binary telemetry & 7-bit SysEx protocol
├── viz/        # RGB565 palettes, integer gfx primitives, 5 C scenes + BBS preview, QR generator
├── ui/         # Zero-menu-diving hardware UI, 1.5s HUD arc overlays, GLO system screen, LEDs
├── dsp/        # Q15 fixed-point 256-pt FFT, onset detector, 0-250ms sync delay ring buffer
├── usb/        # USB Device ("FM-1 VIZ" UAC1 + WebMIDI) & standalone USB Host (FM-1 A -> FM-1 B)
├── net/        # Sequential Wi-Fi STA/SoftAP manager, mDNS/DNS helpers, lwIP HTTP/WebSocket server
├── storage/    # CRC-protected SPI flash partitions (Wi-Fi/global config & 24x 128B user presets)
├── drivers/    # ST7789 240x240 RGB565 SPI TFT driver (line-swapped DMA)
├── hal/        # Platform Hardware Abstraction Layer header (hal.h)
├── platform/   # Target adapters: wl82/ (JieLi AC7911B SDK) & host/ (Linux emulator/tests)
└── app/        # Top-level fm1_viz_app_t mode orchestrator + src/main.c entry point

bbs/            # Self-hosted Browser-Based "Sister" (WebGL/Canvas, Mediabunny MP4, waveform monitor)
scripts/        # pack_bbs.py -> builds ~18 kB gzipped BBS & generates src/net/bbs_assets.h
tests/          # Milestone 1-4 C & Node.js verification suites
```

## Build & Verify (Host / Linux)

```bash
# Pack gzipped BBS bundle, compile host emulator, and run all 4 milestone test suites
make all

# Run individual milestone test suites
make test-m1   # viz_frame_t, protocol/SysEx, 5 C scenes, ST7789, HW UI/LEDs, USB Device
make test-m2   # BBS gzipped bundle, Mediabunny ISO BMFF MP4 muxer, Auto-Rec state machine
make test-m3   # SPI flash store, pure-C QR code, sequential Wi-Fi/mDNS/DNS, HTTP/WS server
make test-m4   # Q15 fixed-point FFT, sync delay, standalone USB Host Mode 1, mode switching
```

### Live Local BBS Emulator

Run FM-1 (B) locally on Linux and open the self-hosted gzipped BBS app in your browser:

```bash
./build/fm1_viz_host --port 8080
# Open http://127.0.0.1:8080/ in Chrome/Edge
```

## Building for JieLi AC7911B (`ac791n` / `wl82` SDK)

1. Generate the flash-embedded gzipped BBS asset header:
   ```bash
   python3 scripts/pack_bbs.py
   ```
2. Add `src/` (excluding `src/platform/host/`) to your `wl82` SDK application build with `-DFM1_TARGET_WL82=1` and call `fm1_viz_main()` from your `wl82` application task.
3. Map board-specific encoder/key-matrix/LED GPIO pins in `src/platform/wl82/hal_wl82.c` and register USB Product String `"FM-1 VIZ"` in the `wl82` USB descriptor table.
4. Or run directly via `Makefile`:
   ```bash
   # Compile-check all FM1_TARGET_WL82=1 sources locally against SDK interface stubs
   make wl82-check

   # Cross-compile against a local JieLi AC7911B wl82 SDK & pi32v2 toolchain
   make firmware-wl82 WL82_SDK_DIR=/path/to/ac791n_wl82_sdk
   ```

## Gitea Actions CI / Automated Releases (Docker-in-Docker)

Built for `docker.io/gitea/runner:5-dind` using self-contained Dockerfiles (`docker/Dockerfile.build` and `docker/Dockerfile.wl82`):

* [`.gitea/workflows/ci.yml`](.gitea/workflows/ci.yml): Runs on every push and PR — builds & tests inside `docker/Dockerfile.build` (packing `bbs.html.gz`, building `fm1_viz_host`, compile-checking all 17 `FM1_TARGET_WL82=1` units, running M1–M4 tests), optionally cross-compiles `libfm1_viz_wl82.a` in Docker when `WL82_DOCKER_IMAGE` (or `WL82_TOOLCHAIN_URL` + `WL82_SDK_REPO`) repository variables are set, and uploads `fm1-viz-dist.tar.gz`.
* [`.gitea/workflows/release.yml`](.gitea/workflows/release.yml): Runs on `v*` tags or manual `workflow_dispatch` — runs the containerized build/tests, packages `fm1-viz-<tag>.tar.gz` + SHA256 checksums, and attaches release assets directly via Gitea's REST API.
* Run the identical containerized build locally with `make docker-build`.
