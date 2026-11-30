<p>
  <img src="docs/assets/vizardfm-logo.svg" alt="VizardFM" height="68">
</p>

# VizardFM — Tactile Audio-Reactive Visual Synth for the M-VAVE FM-1

**Homepage & Web Flasher:** https://vizardfm.com · **Live Browser Playground:** https://vizardfm.com/playground

**VizardFM** turns an **M-VAVE FM-1** into a dedicated, hands-on **hardware visual synthesizer** and live VJ controller — paired with a self-hosted **Browser-Based "Sister" (BBS)** web app for full-screen 1080p/4K projection, live shader authoring, and automatic MP4 video recording.

Plug a synth, groovebox, second FM-1, or computer audio into VizardFM and every knob, button, and backlit key becomes an immediate, zero-menu-diving performance instrument for real-time visuals.

![VizardFM Bench — Virtual M-VAVE FM-1 hardware (C firmware) running side-by-side with the Browser-Based Sister (BBS) workspace](docs/screenshots/bench-workspace.png)

---

## What VizardFM Does

### 9 Built-in Visual Engines + Custom GLSL Shaders
Every built-in engine runs natively on the FM-1's 240×240 color TFT **and** at full 1080p/4K resolution in the BBS web app:

- **Vizard Hat** *(Scene 1)* — Signature audio-reactive 5-bar D3 wizard-hat logo equalizer featuring **8 Motion modes** *(EQ Pulse, back-to-front 3D Carousel, Slide Out, Undulate, Flip Stack, Orbit Fan, Accordion, Cascade)*, **8 Color modes** *(Logo Classic, Cycle Down/Up, Beat Shift, Palette Map/Cycle, Audio Heat, Neon Split)*, **8 ALGO-tinted Backdrops** *(Prism Aura, Synth Grid, Radial Glow, Starfield, Scanlines, Pulse Rings, Diag Stripes, Spectrum Wall)*, and **8 Depth Styles** *(D3 Extrude, Double Depth, Neon Outline, Split Shade, Ghost Echo, LED Blocks, Floor Mirror, Flat Crisp)*, plus continuous React, Speed, Gap, and Scale knobs.
- **Horizon World** — A composable 5-layer retro-phosphor parallax world where each knob picks an independent layer (including `None`) across **Main Characters** with signature animated special actions *(Muscle Car, Groover, Cowboy, Motorbike, Dirt Bike wheelies, Penny-Farthing tumbles, Cloud Rider lightning, Capybara belly rubs, Breakdancing Robot)*, **Backgrounds** *(Trees, Street Life, Wild Animals, Morphing Shapes, Singing Choir, Bird Flocks, Bunnies, Traffic, Ball Toss)*, **Landscapes** *(Mountains, Midnight City, Beach & Ocean, Psychedelic Terrain, Cloud Sea, Giant Robots, Giant Faces, Morphing Blobs)*, **Skies** *(Sun & Clouds, Rainy Night, Deep Space, Fireworks, Snow, Alien Mothership, Tornado Eye, Bubbles)*, and **Audio Visualizers** *(Spectrum Bars, Waveform, 3D Mesh, Vectorscope, Radial Halo, Frequency Tunnel, Waterfall, Liquid Mesh)* — plus **Camera Zoom (`50%–200%`)** and **6 factory presets**.
- **Zenith World** — A composable 5-layer **top-down vertical scrolling** aerial world (`None` + 8 choices per layer) featuring **Main Characters** with animated special actions *(Plane barrel-roll lasers, Helicopter spin shockwaves, UFO warp rings, Phoenix solar flare, Big Bee waggle dance, Flying Pig turbo-flap, Revolving 3 Circles slingshot, arms-wide Groover star-dive)*, **Backgrounds** *(Monsters, pixelated Alien Invaders, Birds, Planes, Small UFOs, Winged Sheep, Flies, Conway's Game of Life creatures)*, **Troposphere** *(Sparse/Dense Clouds, Bubbles, vertical Speed Streaks, multi-directional Lasers, Explosions, Wind Gusts, Flying Leaves)*, **Ground** *(Cityscape, Mountains/Rivers/Lakes, Trees, Giant Spaceship top hull, Army Vehicles, Wavy Ocean, right-angled Trippy Zig-Zags, Matrix Text)*, and **8 vertical/top-down Audio Visualizers** — plus **Camera Zoom (`50%–200%`)** and **3 factory presets**.
- **Talking Head** — A bold, simple-graphics 5-layer broadcast scene (`None` + 8 choices per layer, rendered back-to-front as **Backdrop → Host → Desk → Ad Screen → Atmosphere**) featuring audio-reactive **Hosts** *(News Anchor, Charlie, Monster, Robot, Clown, Frog, Giant Baby, Ghost)*, **Desks** *(News Desk, DJ Booth, Synth Console, Podium, Bar Counter, Arcade Cabinet, Control Panel, Cauldron Altar)*, chunky large-pixel bottom **Ad Screens** *(BUY NOW!, Breaking News, OBEY, Free Pizza, Call 555, Test Pattern, Soda Pop, Vote Yes)*, **Backdrops** *(Velvet Curtain, Fire, Crowd, City Skyline, Sunburst Rays, Starfield, Brick Wall with audio-lit bricks, Audio Wall)*, and **Atmosphere FX** *(Smoke, Wind & Leaves, Rain, Confetti, CRT Glitch, Spotlights, Snow, Camera Flashes)* — plus **Camera Zoom (`50%–200%`)** and **3 factory presets**.
- **EYESY Orbit** — Procedural audio-reactive geometric orbits with zoom-feedback trails.
- **Tek P31 Scope** — Phosphor Lissajous X–Y oscilloscope with persistence, FM modulation, and graticule.
- **Atari C240** — Symmetrical pulsing concentric diamonds and orbiting satellites inspired by vintage video music hardware.
- **LZX Rasterizer** — Analog-style scanline warp, posterization, and video feedback.
- **DX7 Wireframe** — 3D-projected FM carrier/modulator wireframe waves.
- **Custom GLSL Shader** — Write or paste your own WebGL fragment shaders in BBS with live knob/audio uniforms (`u_bands[16]`, `u_rms`, `u_beat`, `u_knob1..8`) and stream a live 60×60 preview back onto the FM-1's screen.

### Screenshots

**Vizard Hat — Virtual FM-1 (240×240 C Engine) + BBS Graphics-Only Mode** *(Audio-reactive 5-bar D3 wizard-hat visualizer with Prism Aura backdrop and ALGO palette tinting)*:

![Vizard Hat Bench View — Virtual FM-1 and BBS Graphics-Only mode](docs/screenshots/bench-vizard-hat.png)

**Horizon World — Virtual FM-1 (240×240 C Engine) + BBS Graphics-Only Mode** *(Cloud Rider lightning, Giant Robots, Bird Flocks, Alien Mothership, and Liquid Mesh)*:

![Horizon World Bench View — Virtual FM-1 and BBS Graphics-Only mode](docs/screenshots/bench-horizon-world.png)

**Zenith World — Virtual FM-1 (240×240 C Engine) + BBS Graphics-Only Mode** *(Plane, Alien Invaders, Lasers, Cityscape, and Radar Sweep)*:

![Zenith World Bench View — Virtual FM-1 and BBS Graphics-Only mode](docs/screenshots/bench-zenith-world.png)

**Talking Head — Virtual FM-1 (240×240 C Engine) + BBS Graphics-Only Mode** *(Clown, DJ Booth, bottom chunky-pixel BUY NOW! Ad Screen, audio-lit Brick Wall, and Confetti)*:

![Talking Head Bench View — Virtual FM-1 and BBS Graphics-Only mode](docs/screenshots/bench-talking-head.png)

**EYESY Orbit — Virtual FM-1 (240×240 C Engine) + BBS Graphics-Only Mode:**

![EYESY Orbit Bench View — Virtual FM-1 and BBS Graphics-Only mode](docs/screenshots/bench-eyesy-orbit.png)

**Tek P31 Scope — Virtual FM-1 (240×240 C Engine) + BBS Graphics-Only Mode:**

![Tek P31 Scope Bench View — Virtual FM-1 and BBS Graphics-Only mode](docs/screenshots/bench-tek-scope.png)

**Atari C240 — Virtual FM-1 (240×240 C Engine) + BBS Graphics-Only Mode:**

![Atari C240 Bench View — Virtual FM-1 and BBS Graphics-Only mode](docs/screenshots/bench-atari-c240.png)

**LZX Rasterizer — Virtual FM-1 (240×240 C Engine) + BBS Graphics-Only Mode:**

![LZX Rasterizer Bench View — Virtual FM-1 and BBS Graphics-Only mode](docs/screenshots/bench-lzx-rasterizer.png)

**DX7 Wireframe — Virtual FM-1 (240×240 C Engine) + BBS Graphics-Only Mode:**

![DX7 Wireframe Bench View — Virtual FM-1 and BBS Graphics-Only mode](docs/screenshots/bench-dx7-wireframe.png)

**Custom GLSL Shader — Virtual FM-1 (Live 60×60 Streamed Preview) + BBS WebGL Mode:**

![Custom GLSL Shader Bench View — Virtual FM-1 60x60 preview and BBS WebGL mode](docs/screenshots/bench-custom-glsl.png)

**Native 240×240 M-VAVE FM-1 Hardware TFT Renders (All 10 Presets)** *(Top: Vizard Hat, EYESY Orbit, Tek P31 Scope, Atari C240, LZX Rasterizer · Bottom: DX7 Wireframe, Horizon World, Zenith World, Talking Head, Custom GLSL Preview)*:

![Native 240x240 RGB565 renders from the FM-1 hardware engine across all 10 presets](docs/screenshots/fm1-tft-scenes.png)

### Key Capabilities

- **Zero-Menu-Diving Hardware Control:** The FM-1's screen stays full-frame visuals at all times (with clean 1.5 s translucent arc readouts only while turning a knob, plus an isolated 2-square top-right page indicator untouched by trails or effects). All 7 encoders, the `MASTER` sensitivity pot, function buttons (`FX` trails, `ENV` beat punch, `LFO` drift, `ARP` 2-way/4-way kaleidoscope symmetry, `SEQ` auto-randomizer, `PLAY` freeze, `REC` tap tempo — solid red only while recording), and all **27 backlit keys** (**Black Keys 1–10** for instant scene/preset hot-selects + **White Keys 1–15** for momentary **VJ effects** like invert, flash, glitch, spin, mosaic, RGB split, and beat drop) work immediately.
- **Smart Auto-Randomize & Instant Randomizers:** Let visuals evolve automatically every N bars or seconds across any combination of **Presets**, **Options**, and **Colors** (`28` global palettes via `ALGO`), tap **`SEL`** for 1-tap **Instant Randomize** (follows active `SEQ` mode or randomizes All when `SEQ` is off; `EDIT + SEL` randomizes Options + Colors), or trigger targeted **Rand Opts** (`EDIT + SEQ` / `;`), **Rand Preset** (`EDIT + PLAY` / `'`), and **Rand Colors** (`EDIT + REC` / `\`) on hardware or in the browser.
- **Three Ways to Play + TRS/BLE MIDI & Dual-Core Rendering:**
  - **Standalone Pocket Visualizer (USB-C Host):** Connect another FM-1 (or class-compliant UAC1 synth/groovebox) via a powered USB hub with `USB ROLE: HOST` in `GLO`. VizardFM captures live **UAC1 USB audio (16/24-bit, 44.1/48 kHz)** + **USB-MIDI clock/notes** and runs local Q15 fixed-point FFT visuals on its screen (speaker/headphone **Audio Thru** is muted by default to prevent double playback and can be toggled on anytime in `GLO`).
  - **Wired USB-C BBS (CDC-NCM Ethernet + WebMIDI + Audio):** Plug VizardFM into a computer or phone over USB-C and it simultaneously exposes **USB-MIDI**, **UAC1 Audio**, and a driverless **USB CDC-NCM Ethernet adapter** (`http://192.168.7.1` / `http://vizard.local`, always shown in the short-press `GLO` menu) serving the self-hosted BBS web UI, WebSockets, and 60x60 shader streaming directly over USB-C without touching your internet connection.
  - **Wi-Fi Companion, Decoupled USB Host + Wi-Fi & Power Saving:** **USB Role** (`DEVICE` vs `HOST`) and **Wi-Fi** (`OFF` / `SOFTAP` / `STA`) are completely decoupled in the short-press `GLO` menu — run **FM-1 (A) -> FM-1 (B) USB Host audio** at the same time as Wi-Fi BBS (FM-1 streams its live 16-band Q15 FFT upstream to BBS over WebSocket so your projector dances to FM-1 (A) with zero audio cables!), or power **Wi-Fi** and **BLE-MIDI** off independently (true RF hardware off, persisted in flash). **USB ECO** auto-pauses SoftAP after 30 s on USB-C Device with 0 Wi-Fi clients, with adaptive 300 ms idle beacons and 500 ms idle BLE advertising. *(Note: browsers restrict Mic/USB & System Audio on plain `http://` LAN IPs; enable `chrome://flags/#unsafely-treat-insecure-origin-as-secure` for the FM-1's IP or use HTTPS + USB WebMIDI.)*
  - **3.5 mm TRS MIDI IN & BLE-MIDI Peripheral:** Sync BPM clock (`0xF8`), trigger beat pulses (Note On), modulate knobs `K1–K8` (`CC 1–8`) and palettes (`CC 9`), or switch scenes (`Program Change`) from any hardware synth via the **3.5 mm TRS MIDI jack** (UART1 DMA) or wirelessly via **BLE-MIDI** (`VizardFM XXXX`), active across all modes.
  - **Dual-Core CPU1 Rendering & 360 MHz Clock Sync:** Automatically normalizes the AC7911B to full **360 MHz** (even under `m-bootloader`) and splits 240x240 symmetry, 360-degree spin rotation, pixel stingers, and framebuffer copies across **CPU0 + CPU1** with automatic single-core fallback.
- **Clean Projection & Automatic MP4 Video Recording:** Press **`O`** (or `HOME` on hardware) for distraction-free **Graphics-Only Mode** on a projector or capture card, or record clean 60 fps H.264/AAC MP4 videos directly from the browser canvas (HUD overlays are never burned into the recording). **Auto-Record** automatically starts recording the moment your music crosses a draggable dBFS threshold on the live waveform monitor and stops/saves when you finish playing.
- **Preset & Palette Designer:** Craft custom 3-stop RGB565 color palettes and save up to 24 presets directly into the FM-1's onboard flash.
- **Audio-to-Visual Sync Delay:** Dial in `0–250 ms` of delay (`EDIT + KNOB 2`) so visuals stay locked to the beat even over Bluetooth speakers or large PA systems.

> **Full End-User Manual:** See [docs/USER_GUIDE.md](docs/USER_GUIDE.md) — also built right into the BBS web app via the **? Guide** button, `?` hotkey, or `/docs` URL.

---

## Developer & Build Guide

VizardFM is a custom visual-only firmware for a dedicated **M-VAVE FM-1** unit (**FM-1 B**, JieLi AC7911B / `wl82`) paired with the self-hosted **Browser-Based "Sister" (BBS)** web application served directly from SPI flash.

### Architecture Overview

```text
src/
├── core/       # Unified viz_frame_t pipeline, 48B binary telemetry & 7-bit SysEx protocol
├── viz/        # RGB565 palettes, integer gfx primitives, 9 C scenes (scenes/) + BBS preview, QR generator
├── ui/         # Zero-menu-diving hardware UI, 1.5s HUD arc overlays, GLO system screen, LEDs
├── dsp/        # Q15 fixed-point 256-pt FFT, onset detector, 0-250ms sync delay ring buffer
├── usb/        # USB Device ("VizardFM" UAC1 + WebMIDI), TRS MIDI UART parser, UAC1+MIDI host parser & Mode 1 bridge
├── net/        # Sequential Wi-Fi STA/SoftAP manager, USB CDC-NCM Ethernet bridge, bare-metal mini_tcp + HTTP/WS server
├── storage/    # CRC-protected SPI flash partitions (Wi-Fi/global config & 24x 128B user presets)
├── drivers/    # ST7789 240x240 RGB565 SPI TFT driver (line-swapped DMA)
├── hal/        # Platform Hardware Abstraction Layer header (hal.h)
├── platform/   # Target adapters: fm1/ (felucca-bsp, CPU1 dual-core, TRS MIDI, BLE-MIDI, CDC-NCM, UAC1 Host, Wi-Fi), wl82/ & host/
└── app/        # Top-level fm1_viz_app_t mode orchestrator + src/main.c entry point

bbs/            # Self-hosted Browser-Based "Sister" (Canvas/WebGL scenes, Mediabunny MP4, waveform monitor)
docs/           # End-user guide (USER_GUIDE.md) & README screenshots (screenshots/)
scripts/        # pack_bbs.py -> builds gzipped BBS & generates src/net/bbs_assets.h; build_fm1_fwsc.py
tests/          # Milestone 1-4 C & Node.js verification suites
```

### Build & Verify (Host / Linux)

```bash
# Pack gzipped BBS bundle, compile host emulator, and run all 4 milestone test suites
make all

# Run individual milestone test suites
make test-m1   # viz_frame_t, protocol/SysEx, C scenes, ST7789, HW UI/LEDs, USB Device
make test-m2   # BBS gzipped bundle, Mediabunny ISO BMFF MP4 muxer, Auto-Rec state machine
make test-m3   # SPI flash store, pure-C QR code, sequential Wi-Fi/mDNS/DNS, HTTP/WS server
make test-m4   # Q15 fixed-point FFT, sync delay, standalone USB Host Mode 1, mode switching
```

#### Live Local BBS & Virtual FM-1 Hardware Bench

Run Vizard locally on Linux and test the real C firmware alongside the live self-hosted BBS app in your browser:

```bash
./build/vizard_host --port 8080
# Split-screen Virtual FM-1 + BBS: http://127.0.0.1:8080/bench
# Virtual FM-1 Hardware only:      http://127.0.0.1:8080/sim
# BBS Web App only:                http://127.0.0.1:8080/
```

### Building & Flashing for M-VAVE FM-1 (JieLi AC7911B / `wl82`)

Vizard builds a real, flashable **`.fwsc`** firmware package (`build/fm1/vizard.fwsc`) using JieLi's Linux `pi32v2` Clang toolchain, the MPL-2.0 [hugelton/felucca-bsp](https://github.com/hugelton/felucca-bsp) hardware layer, and the 3 Apache-2.0 boot/config blobs from `fw-AC79_AIoT_SDK`:

```bash
# Build inside docker/Dockerfile.wl82 (automatically used by Gitea Actions when WL82_TOOLCHAIN_URL & WL82_SDK_REPO are set)
docker build -f docker/Dockerfile.wl82 -t vizard-wl82:local .
docker run --rm -u $(id -u):$(id -g) -v "$PWD:/work" -w /work vizard-wl82:local make bbs firmware-fm1

# Flash build/fm1/vizard.fwsc to your M-VAVE FM-1 over USB-MIDI
python3 build/fm1/fm1_install.py build/fm1/vizard.fwsc
```

> **Recovery Safety:** The FM-1 build includes M-UPGRADE USB-MIDI OTA support (so you can reflash or return to stock/Felucca anytime over USB-MIDI) plus a 2-failed-boot watchdog guard that automatically enters UBOOT recovery if a boot ever fails.

### Gitea Actions CI / Automated Releases (Docker-in-Docker)

Built for `docker.io/gitea/runner:5-dind` using self-contained Dockerfiles (`docker/Dockerfile.build` and `docker/Dockerfile.wl82`):

* [`.gitea/workflows/ci.yml`](.gitea/workflows/ci.yml): Runs on every push and PR — builds & tests inside `docker/Dockerfile.build`, compiles the real flashable `build/fm1/vizard.fwsc` inside `docker/Dockerfile.wl82` when `WL82_TOOLCHAIN_URL` + `WL82_SDK_REPO` (or `WL82_DOCKER_IMAGE`) are set, and uploads `vizard-dist.tar.gz` + `vizard.fwsc`.
* [`.gitea/workflows/release.yml`](.gitea/workflows/release.yml): Runs on `v*` tags (`git tag v1.0.0 && git push origin v1.0.0`) or manual `workflow_dispatch` — builds & attaches **`vizard-<tag>.fwsc`** (flashable FM-1 firmware), **`vizard-<tag>-app.bin`**, **`fm1_install.py`**, `vizard-<tag>.tar.gz`, `vizard-<tag>-bbs.html.gz`, `vizard-<tag>-linux-amd64`, and `SHA256SUMS.txt` directly to a Gitea Release via [scripts/publish_gitea_release.py](scripts/publish_gitea_release.py).
* Run the identical containerized host build locally with `make docker-build`.

---

## License

VizardFM is released under the [Mozilla Public License 2.0 (MPL-2.0)](LICENSE). Flashable FM-1 firmware images link with [felucca-bsp](https://github.com/hugelton/felucca-bsp) (MPL-2.0) and JieLi `fw-AC79_AIoT_SDK` boot/config blobs (Apache-2.0).
