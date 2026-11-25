# Vizard — M-VAVE FM-1 Visual Firmware & Browser-Based "Sister" (BBS)

**Vizard** is a custom visual-only firmware for a dedicated **M-VAVE FM-1** unit (**FM-1 B**, JieLi AC7911B / `wl82`) paired with a self-hosted **Browser-Based "Sister" (BBS)** web application served directly from SPI flash.

> **End-User Documentation:** See [docs/USER_GUIDE.md](docs/USER_GUIDE.md) (also built into the BBS web app via the **? Guide** button, `?` hotkey, or `/docs` URL).

## Architecture Overview

```text
src/
├── core/       # Unified viz_frame_t pipeline, 48B binary telemetry & 7-bit SysEx protocol
├── viz/        # RGB565 palettes, integer gfx primitives, 5 C scenes + BBS preview, QR generator
├── ui/         # Zero-menu-diving hardware UI, 1.5s HUD arc overlays, GLO system screen, LEDs
├── dsp/        # Q15 fixed-point 256-pt FFT, onset detector, 0-250ms sync delay ring buffer
├── usb/        # USB Device ("Vizard" UAC1 + WebMIDI) & standalone USB Host (FM-1 A -> FM-1 B)
├── net/        # Sequential Wi-Fi STA/SoftAP manager, mDNS/DNS helpers, lwIP HTTP/WebSocket server
├── storage/    # CRC-protected SPI flash partitions (Wi-Fi/global config & 24x 128B user presets)
├── drivers/    # ST7789 240x240 RGB565 SPI TFT driver (line-swapped DMA)
├── hal/        # Platform Hardware Abstraction Layer header (hal.h)
├── platform/   # Target adapters: wl82/ (JieLi AC7911B SDK) & host/ (Linux emulator/tests)
└── app/        # Top-level fm1_viz_app_t mode orchestrator + src/main.c entry point

bbs/            # Self-hosted Browser-Based "Sister" (WebGL/Canvas, Mediabunny MP4, waveform monitor)
scripts/        # pack_bbs.py -> builds gzipped BBS & generates src/net/bbs_assets.h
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

Run Vizard locally on Linux and open the self-hosted gzipped BBS app in your browser:

```bash
./build/vizard_host --port 8080
# Open http://127.0.0.1:8080/ in Chrome/Edge
```

## Building & Flashing for M-VAVE FM-1 (JieLi AC7911B / `wl82`)

Vizard builds a real, flashable **`.fwsc`** firmware package (`build/fm1/vizard.fwsc`) using JieLi's Linux `pi32v2` Clang toolchain, the MPL-2.0 [hugelton/felucca-bsp](https://github.com/hugelton/felucca-bsp) hardware layer, and the 3 Apache-2.0 boot/config blobs from `fw-AC79_AIoT_SDK`:

```bash
# Build inside docker/Dockerfile.wl82 (automatically used by Gitea Actions when WL82_TOOLCHAIN_URL & WL82_SDK_REPO are set)
docker build -f docker/Dockerfile.wl82 -t vizard-wl82:local .
docker run --rm -u $(id -u):$(id -g) -v "$PWD:/work" -w /work vizard-wl82:local make bbs firmware-fm1

# Flash build/fm1/vizard.fwsc to your M-VAVE FM-1 over USB-MIDI
python3 build/fm1/fm1_install.py build/fm1/vizard.fwsc
```

> **Recovery Safety:** The FM-1 build includes M-UPGRADE USB-MIDI OTA support (so you can reflash or return to stock/Felucca anytime over USB-MIDI) plus a 2-failed-boot watchdog guard that automatically enters UBOOT recovery if a boot ever fails.

## Gitea Actions CI / Automated Releases (Docker-in-Docker)

Built for `docker.io/gitea/runner:5-dind` using self-contained Dockerfiles (`docker/Dockerfile.build` and `docker/Dockerfile.wl82`):

* [`.gitea/workflows/ci.yml`](.gitea/workflows/ci.yml): Runs on every push and PR — builds & tests inside `docker/Dockerfile.build`, compiles the real flashable `build/fm1/vizard.fwsc` inside `docker/Dockerfile.wl82` when `WL82_TOOLCHAIN_URL` + `WL82_SDK_REPO` (or `WL82_DOCKER_IMAGE`) are set, and uploads `vizard-dist.tar.gz` + `vizard.fwsc`.
* [`.gitea/workflows/release.yml`](.gitea/workflows/release.yml): Runs on `v*` tags (`git tag v1.0.0 && git push origin v1.0.0`) or manual `workflow_dispatch` — builds & attaches **`vizard-<tag>.fwsc`** (flashable FM-1 firmware), **`vizard-<tag>-app.bin`**, **`fm1_install.py`**, `vizard-<tag>.tar.gz`, `vizard-<tag>-bbs.html.gz`, `vizard-<tag>-linux-amd64`, and `SHA256SUMS.txt` directly to a Gitea Release via [scripts/publish_gitea_release.py](scripts/publish_gitea_release.py).
* Run the identical containerized host build locally with `make docker-build`.
