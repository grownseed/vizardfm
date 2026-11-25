# Vizard — M-VAVE FM-1 Visual Firmware & Browser-Based "Sister" (BBS) Specification

## 1. Project Overview
Build a custom visual-only firmware for a dedicated **M-VAVE FM-1** unit (**FM-1 B**) paired with a self-hosted **Browser-Based "Sister" (BBS)** web application.

* **FM-1 (B)** acts as a standalone tactile visual synthesizer and hardware controller (rendering on its 240×240 ST7789 SPI TFT and displaying menus/status/QR codes).
* **BBS** runs on a PC or mobile browser, served directly from FM-1 (B)'s SPI flash, acting as a high-resolution (1080p/4K) WebGL/Canvas visual renderer, audio router/analyzer, preset designer, and MP4 recorder.
* **No Raw Pixel Streaming:** High-resolution visuals are never streamed over USB or Wi-Fi. Both FM-1 (B) and BBS run synchronized visual engines fed by a unified lightweight telemetry struct (`viz_frame_t`).

---

## 2. Target Hardware & Constraints
* **SoC:** JieLi AC7911B (`ac791n` / `wl82` SDK), ~3.9 MB XIP SPI flash, built-in 2.4 GHz Wi-Fi (`802.11b/g/n`), USB 2.0 Full-Speed (12 Mbps) OTG controller.
* **Display:** 240×240 RGB565 ST7789 SPI TFT.
* **Controls:** 7 endless rotary encoders (`PRESETS`, `ALGORITHM`, `SELECT`, `KNOB 1–4`), 1 analog potentiometer (`MASTER`), 14 backlit function/octave buttons, 27 backlit silicone keys (`F3–G5`).
* **Power:** Internal 2000 mAh LiPo battery.
* **Memory Constraint:** SRAM is tight when running Wi-Fi (`lwIP`) + USB simultaneously. USB Host mode and Wi-Fi modes must be mutually exclusive at runtime, and Wi-Fi STA and SoftAP should switch sequentially rather than running concurrent `AP+STA`.

---

## 3. Unified Internal Pipeline (`viz_frame_t`)
Both direct hardware audio input and browser-routed telemetry populate the exact same internal state structure on FM-1 (B):

    typedef struct {
        uint8_t bands[16];   // 0–255 frequency band energy
        uint8_t rms;         // Overall loudness
        uint8_t beat_pulse;  // Onset / transient trigger
        uint8_t scene_id;    // Active visualizer scene index
        uint8_t palette_id;  // Active color palette index
        uint8_t params[8];   // Current values across 2 pages of KNOB 1–4
        uint8_t flags;       // Bitmask: FX trails, beat punch, LFO drift, symmetry, freeze
    } viz_frame_t;

---

## 4. Three Connection & Operating Modes
FM-1 (B) supports three connection topologies via boot-time detection plus manual override (`OCT−` / `OCT+` in the `GLO` System screen or boot button combo):

### Mode 1: Direct Standalone USB-C (`FM-1 A` → `FM-1 B`)
* **Trigger:** `0V` detected on USB-C VBUS on boot (no PC/phone host connected) and no wireless override held.
* **Behavior:** Wi-Fi stays OFF to conserve SRAM/battery. FM-1 (B) forces **USB Host mode** (`usb_host_mount()`) in software without requiring 5V VBUS power over a passive USB-C cable (since FM-1 A runs on its own battery).
* **Data Flow:** FM-1 (B) enumerates FM-1 (A)'s UAC1 Audio IN and MIDI IN endpoints directly, runs a local fixed-point FFT / envelope follower on incoming PCM frames, populates `viz_frame_t`, and renders exclusively on its 240×240 TFT. (Optional audio pass-through to FM-1 B's CS4344 DAC / headphone out).

### Mode 2: Wi-Fi Client / Station (`STA` Mode)
* **Trigger:** Boots into USB Device mode (`UAC1 Audio Out` + `USB MIDI`, custom USB Product String `"Vizard"`) or wireless battery mode; attempts to connect to saved 2.4 GHz router credentials in flash for ~5 seconds.
* **Behavior:** Joins LAN, registers mDNS (`http://vizard.local`), serves the gzipped BBS single-page app via `lwIP` HTTP server, and renders a scannable LAN URL QR code on the 240×240 TFT.

### Mode 3: Wi-Fi Hotspot (`SoftAP` Mode — Automatic Fallback)
* **Trigger:** No saved Wi-Fi credentials or router connection timeout (5s) / live gig usage.
* **Behavior:** Spins up Wi-Fi AP (`SSID: Vizard`), serves BBS at `http://192.168.4.1`, displays QR code on TFT, and provides a Wi-Fi provisioning form to save STA credentials to flash.

### Browser Hub Telemetry Flow (Modes 2 & 3 + Wired USB-C)
* **Audio Capture & Analysis (In Browser):** BBS captures audio from any external source (FM-1 A via USB, DAW/system audio via `getDisplayMedia`, mic via `getUserMedia` with echo/noise processing disabled, or external USB interface), plays it locally via WebAudio, and runs a 60 Hz `AnalyserNode` FFT + onset detector.
* **Downstream (`Browser → FM-1 B`):** Sends ~50-byte binary `viz_frame_t` telemetry packets at 60 Hz over **Wi-Fi WebSocket** (wireless) or **USB-C WebMIDI SysEx** (wired). No audio needs to be sent to FM-1 (B).
* **Upstream (`FM-1 B → Browser`):** Streams knob turns, key triggers, and scene/palette changes via WebSocket or MIDI CC so both displays stay synchronized.

---

## 5. FM-1 Hardware UI (Zero Menu-Diving Design)
The 240×240 TFT stays dedicated to full-screen visuals with transient 1.5s HUD arc overlays when knobs move. Button LEDs reflect active states.

### Encoders & Potentiometer
* **`PRESETS`:** Cycle active visual scene/template.
* **`ALGORITHM`:** Cycle color palette (e.g., *DX7 Teal/Olive*, *P31 Green Phosphor*, *Amber CRT*, *Cyber Magenta*, *Monochrome*, plus user palettes).
* **`SELECT`:** Cycle 4-parameter knob page (4-dot corner indicator).
* **`KNOB 1–4`:** Continuous control over active page parameters.
* **`MASTER` (Pot):** Master audio reactivity gain/sensitivity (`0%` ambient drift to `200%` high gain).

### Function Buttons
* **`FX`:** Toggle frame-buffer feedback/trails.
* **`ENV`:** Toggle transient/beat punch vs. smooth RMS response.
* **`LFO`:** Toggle autonomous drift/auto-morph modulation.
* **`ARP`:** Cycle kaleidoscope/mirror symmetry (`Off` → `2-way` → `4-way`).
* **`SEQ`:** Toggle auto-scene cycling on bar intervals.
* **`PLAY`:** Freeze/pause frame.
* **`REC`:** Tap tempo (LED pulses on beat; turns solid red when BBS is recording MP4).
* **`EDIT` (Hold Shift) + `KNOB 1–4`:** Global adjustments (*TFT Brightness*, *Audio-to-Visual Sync Delay 0–250ms*, *FFT Smoothing*, *Auto-Cycle Bars*).
* **`SAVE`:** Snapshot current scene + parameters to flash.
* **`HOME` (Short):** Dismiss overlays to pure visual canvas.
* **`GLO` (Long):** Open System/Network screen (Wi-Fi status, IP/mDNS, QR code, and `OCT−`/`OCT+` mode switcher).

### 27 Backlit Keys (`F3–G5`)
* **Lower 12 Keys:** Instant 1-press scene hot-select (active key LED lit; `OCT−`/`OCT+` shifts banks of 12).
* **Upper 15 Keys:** Momentary VJ stingers/strobes (color invert, phosphor flash, zoom burst, scanline glitch, camera spin).

---

## 6. Visual Engines & User Extensibility

### Built-in C Scene Engines (`viz_scene_t`)
1. **Critter & Guitari EYESY / ETC style:** Procedural audio-reactive shapes with frame-buffer zoom/rotation trails.
2. **Tektronix P31 / Amber Phosphor X-Y Oscilloscope:** Lissajous traces with persistence decay and subtle graticule.
3. **Atari Video Music (C240):** Symmetrical pulsing concentric diamonds/rings driven by frequency bands.
4. **LZX Videomancer / Rasterizer:** Integer scanline displacement, color keying/posterization, and feedback loops.
5. **80s DX7 Telemetry Wireframe:** 3D-projected carrier/modulator sine waves and ADSR envelope trajectories.

### User Extensibility via BBS
* **Preset & Palette Designer:** Users customize RGB565 palettes, parameter mappings, and modulation curves in BBS and push ~128-byte presets over WebSocket/SysEx into a dedicated **User Presets SPI flash partition** on FM-1 (B).
* **Custom Browser Shaders:** Users can write/paste custom GLSL or Canvas 2D shaders in BBS driven by `u_knob1..8`, `u_bands[16]`, and `u_beat`. For browser-only shaders not present in C firmware, BBS streams a downsampled **60×60 / 80×80 indexed-color preview** (~3.6 KB/frame) back to FM-1 (B)'s TFT.

---

## 7. Browser-Based "Sister" (BBS) UI & MP4 Recording Specs

### Two-Layer Canvas Architecture
* **`#viz-canvas`:** Full-viewport (`100vw × 100vh`) WebGL/Canvas renderer with even pixel dimensions (`Math.floor(dim / 2) * 2` for H.264 compatibility). Only this layer is recorded to MP4.
* **Floating HTML/CSS Overlay:** Auto-hiding HUD + **Graphics-Only Mode** toggle (`G` key or FM-1 `HOME` button) that hides all controls except an optional corner **Independent Audio Signal Waveform** (`220×48 px` `<canvas>` driven by a dedicated `AnalyserNode`, showing live time-domain waveform, green/amber/red peak levels, and a dashed horizontal trigger threshold line).

### MP4 Recording Engine (`Mediabunny` + `WebCodecs`)
* Self-hosted in the gzipped single-file bundle (~28–40 kB total gzipped, served with `Content-Encoding: gzip`).
* Uses `Mediabunny` (`Mp4OutputFormat` + `CanvasSource` H.264 @ 60fps / 12 Mbps + `AudioSampleSource` AAC @ 192 kbps) with `BufferTarget` (default) and optional `StreamTarget` (`showSaveFilePicker`) on desktop for long sets.

### Auto-Record State Machine (`IDLE` → `ARMED` → `RECORDING`)
* When `ARMED`, BBS monitors incoming audio RMS in dBFS every frame (`16.6 ms`).
* Automatically calls `startRecording()` on the exact frame audio crosses `thresholdDb` (default `-45 dBFS`, adjustable on the waveform monitor) and notifies FM-1 (B) to light its `REC` LED solid red.
* Optional **Auto-Stop on Silence** timer (e.g., `Off` / `3s` / `5s`) finalizes the MP4, triggers download (`vizard-<timestamp>.mp4`), and re-arms for the next take.

---

## 8. Recommended Implementation Milestones
1. **Milestone 1:** Core `viz_frame_t` pipeline, modular `viz_scene_t` renderer (240×240 ST7789), hardware button/knob UI + LED mapping, and USB Device mode (`WebMIDI` + `UAC1`).
2. **Milestone 2:** BBS single-page WebGL app with `Mediabunny` auto-triggered MP4 recorder, independent signal waveform monitor, and gzipped bundling.
3. **Milestone 3:** `lwIP` HTTP/WebSocket server on FM-1 (B) with `SoftAP` captive portal, `STA` saved Wi-Fi credentials, mDNS, QR code display, and flash preset storage.
4. **Milestone 4:** Direct `USB Host Mode` (`usb_host_mount()`) on `0V` VBUS boot for standalone `FM-1 A → FM-1 B` operation with local fixed-point FFT.