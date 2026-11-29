# VizardFM User Guide

**Homepage & Web Flasher:** https://vizardfm.com · **Live Playground:** https://vizardfm.com/playground

Welcome to **VizardFM** — a tactile visual synthesizer firmware for the **M-VAVE FM-1** (**FM-1 B**) paired with the self-hosted **Browser-Based "Sister" (BBS)** web app for 1080p/4K rendering, preset design, custom GLSL shaders, and automatic MP4 recording.

---

## 1. Quick Start & Operating Modes

FM-1 (B) running VizardFM automatically chooses its operating mode at power-on and lets you switch modes anytime from the **GLO System Screen** (hold `GLO` for 0.6s, then press `OCT−` / `OCT+`).

### Mode 1: Direct Standalone USB-C (`FM-1 A → FM-1 B`)
* **Best for:** Cable-only live jams without a computer, phone, or Wi-Fi.
* **How to enter:** Boot FM-1 (B) unplugged from a PC (or switch to **Mode 1: USB HOST** from the `GLO` screen via `OCT−`/`OCT+`), and connect FM-1 (A) (or any class-compliant UAC1 synth) via a **powered USB hub** (or powered source unit — FM-1 USB-C does not output 5V VBUS).
* **What happens:** Wi-Fi stays OFF for battery life. FM-1 (B) enumerates UAC1 audio (16/24-bit, 44.1/48 kHz) + USB-MIDI clock/notes, runs local Q15 FFT visuals on its TFT, passes drift-locked audio to headphones, and shows live `UAC`/`MIDI`/`APKT` stats on `GLO`.

### Mode 2: Studio / Home Wi-Fi (`STA` Mode)
* **Best for:** Using BBS on a laptop, tablet, or phone on your studio router.
* **How to enter:** Boot on USB power/PC or hold `GLO` at boot. With Wi-Fi credentials saved in flash, FM-1 (B) joins your 2.4 GHz WPA2 router (10 s timeout).
* **How to open BBS:** Visit the IP shown on `GLO` (or `http://vizardfm.local`) or scan the `GLO` QR code — BBS **auto-connects over Wi-Fi WebSocket** on load.

### Mode 3: Live Gig Hotspot (`SoftAP` Fallback)
* **Best for:** Venues without Wi-Fi or first-time Wi-Fi setup.
* **How to enter:** Activates automatically if no Wi-Fi credentials are saved or if the router is unreachable after 10 seconds.
* **How to open BBS:** Hold `GLO` to scan the **Wi-Fi Join QR** (or join **`VizardFM`**, password **`VIZARDFM`**), then open `http://192.168.4.1` (press `SEL` on `GLO` to toggle Wi-Fi Join / URL QR). Use **Wi-Fi Setup** in BBS (live status + auto-connect) to save your 2.4 GHz router credentials.

### Wired USB-C to BBS (CDC-NCM Ethernet + WebMIDI + Audio)
* In Modes 2 or 3, plug FM-1 (B) into your computer or phone via USB-C. It appears as **`VizardFM FM-1`** (USB-MIDI + UAC1 Audio) **and** a driverless **USB CDC-NCM Ethernet** adapter (`http://192.168.7.1` / `http://vizard.local`) serving the self-hosted BBS & WebSockets over USB-C without affecting your internet connection.
* You can also click **USB WebMIDI** in BBS to stream 60 Hz telemetry and knob/key sync over WebMIDI without Wi-Fi.

### 3.5 mm TRS MIDI IN & BLE-MIDI Peripheral (All Modes)
* Connect any hardware synth/groovebox to the **3.5 mm TRS MIDI IN** jack or pair wirelessly via **BLE-MIDI** (`VizardFM XXXX`): MIDI Clock (`0xF8`) syncs BPM, Note On triggers beat pulses, `CC 1–8` modulate `K1–K8`, `CC 9` picks the palette, and `Program Change` switches scenes.
* Dual-core **CPU1** pixel rendering and **360 MHz** clock normalization run automatically at startup.

---

## 2. FM-1 (B) Hardware Controls

The 240×240 screen opens with a 2-second animated **VizardFM** boot splash (press any button or key to skip immediately), then stays dedicated to full-screen visuals. Turning any knob displays a clean compact bottom setting readout (showing the actual selected option or value, never a raw number) for 1.5 seconds, while a 2-square indicator in the top-right corner shows your active knob page (`Page 1` / `Page 2`).

### Encoders & Master Pot
| Control | Action |
| :--- | :--- |
| **`PRESETS`** | Cycle active visual scene (`1–9` built-in + `10` BBS Custom Shader preview) |
| **`ALGORITHM`** | Cycle global color palette (`28` built-in across all scenes — 12 classic + all 16 Phosphor/World themes — plus user palettes) |
| **`SELECT`** | Toggle between Knob Page 1 (`K1–K4`) and Knob Page 2 (`K5–K8`) |
| **`KNOB 1–4`** | Adjust the 4 parameters on the active knob page |
| **`MASTER` (Pot)** | Master audio reactivity sensitivity (`0%` ambient drift → `100%` nominal → `200%` high gain) |

### Function Buttons & LEDs
| Button | Action | LED Feedback |
| :--- | :--- | :--- |
| **`FX`** | Toggle frame-buffer feedback / motion trails | Lit when ON |
| **`ENV`** | Toggle Beat Punch (transient-reactive) vs. Smooth RMS | Lit in Beat Punch mode |
| **`LFO`** | Toggle autonomous LFO drift / parameter morphing | Lit when ON |
| **`ARP`** | Cycle kaleidoscope mirror symmetry: `Off → 2-Way → 4-Way` | Dim / Amber (2-way) / Green (4-way) |
| **`SEQ`** | Cycle automatic randomizer across all 8 combinations (`Off`, `Presets`, `Options`, `Presets+Opts`, `Colors`, `Presets+Colors`, `Opts+Colors`, `All`); `EDIT + SEQ` = instant **Rand Opts** | Dim / Green / Amber / Lit |
| **`PLAY`** | Freeze / pause the current frame (`EDIT + PLAY` = instant **Rand Preset**) | Amber when frozen |
| **`REC`** | Tap tempo (2–4 taps sets BPM; `EDIT + REC` = instant **Rand Colors**) | **Solid red** while BBS records MP4 (off when idle) |
| **`EDIT` + `KNOB 1–4`** | Hold `EDIT` (Shift) and turn knobs for Global Settings (see below) | — |
| **`SAVE`** | Snapshot current scene, palette, params & flags to flash | Brief confirmation toast |
| **`HOME` (Short)** | Dismiss HUD / `GLO` screen & toggle BBS **Graphics-Only Mode** | Lit when overlay open |
| **`GLO` (Long 0.6s)** | Open System/Network screen (Wi-Fi status, IP/mDNS, QR code) | Green when open |
| **`OCT−` / `OCT+`** | Shift 10-key scene/preset bank (or switch Operating Mode in `GLO` screen) | Shows active bank |

### Global Settings (`Hold EDIT + KNOB 1–4`)
* **`EDIT + KNOB 1` — TFT Brightness:** Adjust display backlight (`4%–100%`).
* **`EDIT + KNOB 2` — Sync Delay (`0–250 ms`):** Compensate for Bluetooth speakers, PA distance, or capture latency so visuals lock tightly to the beat.
* **`EDIT + KNOB 3` — FFT Smoothing:** Balance snappy transients (`0%`) vs. fluid ambient motion (`100%`).
* **`EDIT + KNOB 4` — Auto-Cycle Bars (`1–32`):** Number of bars between automatic scene changes when `SEQ` is active.

### 27 Backlit Keys (`F3–G5`)
* **Black Keys 1–10 (`F#3–D#5`):** Direct 1-press preset/scene select (`1–10`, active black key stays brightly lit; 11th black key `F#5` unused; use `OCT−`/`OCT+` to switch Bank 1 scenes / Bank 2 flash presets).
* **White Keys 1–15 (`F3–F5`):** Momentary **VJ Effects & Stingers** (active while held; 16th white key `G5` unused):
  1. `F3`: Color Invert
  2. `G3`: Phosphor Flash
  3. `A3`: Radial Zoom Burst
  4. `B3`: Scanline Tear Glitch
  5. `C4`: Continuous 360° Camera Spin
  6. `D4`: Strobe Blackout
  7. `E4`: Solarize Fold
  8. `F4`: 4×4 Mosaic Pixelate
  9. `G4`: RGB Chromatic Split
  10. `A4`: Momentary Mirror X
  11. `B4`: Momentary Mirror Y
  12. `C5`: Max Trail Feedback Smear
  13. `D5`: CRT White Noise Static
  14. `E5`: Fast Palette Hue Rotate
  15. `F5`: Synthetic Beat Drop Pulse

---

## 3. Built-in Visual Engines

| # | Scene | Aesthetic | Page 1 (`K1–K4`) | Page 2 (`K5–K8`) |
| :---: | :--- | :--- | :--- | :--- |
| **1** | **Vizard Hat** | Signature 5-bar D3 wizard-hat equalizer with 8 motions, color cycles & ALGO backdrops | Motion, Color, Backdrop, Depth | React, Speed, Gap, Scale |
| **2** | **EYESY Orbit** | Procedural audio-reactive shapes with zoom trails | Shapes, Radius, Spin, Trails | Zoom, Size, Color, Morph |
| **3** | **Tek P31 Scope** | Lissajous X-Y oscilloscope with phosphor glow & graticule | Freq X, Freq Y, Phase, Persist | Drift, FM Mod, Bloom, Grid |
| **4** | **Atari C240** | Symmetrical pulsing concentric diamonds & satellites | Width, Height, Rings, Trails | Cycle, Shape, Bold, Pulse |
| **5** | **LZX Rasterizer** | Scanline displacement, posterization & video feedback | Warp, Lines, Poster, Key | Feedback, Scroll, Freq, Sync |
| **6** | **DX7 Wireframe** | 3D-projected FM carrier/modulator wireframe waves | Ratio, Index, Tilt, Trails | Speed, Spread, Depth, Glow |
| **7** | **Horizon World** | Composable 5-layer retro-phosphor parallax world (`None` + all choices per layer) | Main, BG, Landscape, Sky | Visualizer, Speed, Opacity, Zoom |
| **8** | **Zenith World** | Composable 5-layer top-down vertical scrolling aerial world (`None` + 8 choices per layer) | Main, BG, Tropo, Ground | Visualizer, Speed, Opacity, Zoom |
| **9** | **Talking Head** | Composable 5-layer bold broadcast scene (`None` + 8 choices per layer, rendered Backdrop → Host → Desk → Ad Screen → Atmo) | Host, Desk, Ad Screen, Backdrop | Atmo, Speed, Opacity, Zoom |
| **10** | **BBS Shader** | Custom GLSL shader rendered in BBS + 60×60 TFT preview | `u_knob1` – `u_knob4` | `u_knob5` – `u_knob8` |

### Vizard Hat Modes & ALGO Tinting
**Vizard Hat** (Scene 1) turns the 5-bar D3 wizard-hat logo into a live audio-reactive equalizer with **ALGO palette tinting** across every backdrop and bar highlight:
* **`K1` Motion:** `EQ Pulse` / `3D Carousel` / `Slide Out` / `Undulate` / `Flip Stack` / `Orbit Fan` / `Accordion` / `Cascade`
* **`K2` Color:** `Logo Classic` / `Cycle Down` / `Cycle Up` / `Beat Shift` / `Palette Map` / `Palette Cycle` / `Audio Heat` / `Neon Split`
* **`K3` Backdrop:** `Prism Aura` / `Synth Grid` / `Radial Glow` / `Starfield` / `Scanlines` / `Pulse Rings` / `Diag Stripes` / `Spectrum Wall`
* **`K4` Depth Style:** `D3 Extrude` / `Double Depth` / `Neon Outline` / `Split Shade` / `Ghost Echo` / `LED Blocks` / `Floor Mirror` / `Flat Crisp`
* **`K5–K8`:** Audio React, Motion Speed, Bar Gap, and Scale.

### Horizon World Layers, Themes & Factory Presets
Every layer in **Horizon World** (Scene 7 — native on FM-1 standalone & full-resolution in BBS with smooth crossfade transitions) includes a **`None`** option at the bottom of its knob plus every choice:
* **`K1` Main Character (`800–6000 Hz`):** `None` / Muscle Car / Groover / Cowboy / Motorbike / **Dirt Bike** *(wheelies)* / **Penny-Farthing** *(tumble & scramble back up)* / **Cloud Rider** *(under-cloud lightning strikes)* / **Capybara** *(sits back & rubs belly)* / **Robot** *(breakdance)*
* **`K2` Background (`250–800 Hz`):** `None` / Trees *(6 species)* / Street Life *(6 characters)* / Wild Animals *(5 species)* / Morphing Shapes *(5 forms)* / Singing Choir / **Bird Flocks** / **Bunnies** / **Traffic** *(mixed cars/trucks/scooters)* / **Ball Toss** *(two figures throwing a ball back & forth)*
* **`K3` Landscape (`100–250 Hz`):** `None` / Wireframe Mountains / Midnight City / Beach & Ocean / Psychedelic Terrain / **Cloud Sea** / **Giant Robots** *(slowly walking colossi)* / **Giant Faces** *(slowly morphing expressions)* / **Morphing Blobs** *(splitting & merging)*
* **`K4` Sky & Weather (`25–100 Hz`):** `None` / Sun & Clouds / Rainy Night / Deep Space / Fireworks / Snowy Sky / **Alien Ship** *(underside of giant mothership + tractor beam)* / **Tornado Eye** *(inside swirling funnel)* / **Bubbles**
* **`K5` Audio Visualizer:** `None` / Spectrum Bars / Waveform / 3D Spectral Mesh / Lissajous Vectorscope / Radial Halo / 3D Frequency Tunnel / Phosphor Waterfall / **Liquid Mesh** *(3D water mesh rippled by falling droplets)*
* **`K6–K8`:** Scroll Speed (`25%–200%`), Landscape Opacity (`0%–100%`), and **Camera Zoom** (`50%–200%`, centered at `100%`; `ALGORITHM` selects from all **28 global color palettes**, and `FX` toggles CRT scanlines).
* **Auto-Randomize & Instant Randomizers:** Press **`SEQ`** (`B` in BBS) on any scene to cycle all 8 combinations of **Presets**, **Options**, and **Colors** (`Off`, `Presets`, `Options`, `Presets+Opts`, `Colors`, `Presets+Colors`, `Opts+Colors`, `All`), or pick directly from the **Auto** mode and **Timer** (`2–16 bars` or `3s–30s`) dropdowns in the BBS deck header. For instant one-shot randomization, press **`;`** (`EDIT + SEQ`) for **Rand Opts**, **`'`** (`EDIT + PLAY`) for **Rand Preset**, or **`\`** (`EDIT + REC`) for **Rand Colors**.
* **Factory Presets (Bank 2 `OCT+` keys `1–6` & BBS Preset panel):** *Outrun Cruise*, *Rainy Groove*, *Dirtbike Snow*, *Neon Motorbike*, *Coastal Drift*, and *Pure Horizon* (pre-seeded into empty flash slots 0–5 without overwriting your saved patches).

### Zenith World Layers, Special Actions & Factory Presets
**Zenith World** (Scene 8) brings the same 5-layer composable retro-phosphor architecture to a **top-down vertical scrolling** perspective, running natively on FM-1 standalone and in full resolution in BBS:
* **`K1` Main Character *(all with animated special actions)*:** `None` / **Plane** *(360° barrel roll + twin plasma lasers)* / **Helicopter** *(360° hover spin + rotor shockwaves)* / **UFO** *(concentric warp pulse + rim strobe)* / **Phoenix** *(solar wing-flare sunburst)* / **Big Bee** *(figure-8 waggle dance + pollen stars)* / **Flying Pig** *(winged pig turbo-flap spin + sparkles)* / **3 Circles** *(revolving orbs supernova slingshot + energy triangle)* / **Groover** *(flying arms-wide star-dive twist)*
* **`K2` Background:** `None` / Monsters / Alien Invaders *(2-frame pixelated sprites)* / Birds / Planes / Small UFOs / Winged Sheep / Flies / Game of Life *(multi-phase Gliders, LWSS, Blinkers & Toads)*
* **`K3` Troposphere:** `None` / Sparse Clouds / Dense Clouds / Bubbles / Speed Streaks *(vertical)* / Lasers *(multi-directional)* / Explosions / Wind Gusts / Flying Leaves
* **`K4` Ground:** `None` / Cityscape / Mountains & Rivers / Trees / Giant Spaceship *(dreadnought top hull)* / Army Vehicles *(slowly moving tanks & APCs)* / Wavy Ocean / Trippy Zig-Zags *(90° right-angled)* / Matrix Text
* **`K5` Vertical Visualizer:** `None` / Dual Side Bars / Vert Waveform / Radar Sweep / Topo Rings / Sonar Ripples / Warp Corridor / Spectrogram / Energy Grid
* **`K6–K8`:** Scroll Speed (`25%–200%`), Atmosphere Opacity (`0%–100%`), and **Camera Zoom** (`50%–200%`, centered at `100%`; `ALGORITHM` selects from all **28 global color palettes**).
* **Factory Presets (Bank 2 `OCT+` keys `7–9` & BBS Preset panel):** *Starfighter*, *Piggy Clouds*, and *Matrix Life* (pre-seeded into empty flash slots 6–8).

### Talking Head Layers & Factory Presets
**Talking Head** (Scene 9) is a bold, simple-graphics 5-layer broadcast scene running natively on FM-1 standalone and in full resolution in BBS. Controls follow the familiar composable layout (`K1–K5`), while layers render strictly back-to-front (**Backdrop → Host → Desk → Ad Screen → Atmosphere**):
* **`K1` Host *(broad audio-reactive features)*:** `None` / News Anchor / Charlie / Monster / Robot / Clown / Frog / Giant Baby / Ghost
* **`K2` Desk:** `None` / News Desk / DJ Booth / Synth Console / Podium / Bar Counter / Arcade Cabinet / Control Panel / Cauldron Altar
* **`K3` Ad Screen *(chunky large-pixel bottom broadcast banner)*:** `None` / BUY NOW! / Breaking News / OBEY / Free Pizza / Call 555 / Test Pattern / Soda Pop / Vote Yes
* **`K4` Backdrop:** `None` / Velvet Curtain / Fire / Crowd / City Skyline / Sunburst Rays / Starfield / Brick Wall / Audio Wall
* **`K5` Atmosphere:** `None` / Smoke / Wind & Leaves / Rain / Confetti / CRT Glitch / Spotlights / Snow / Camera Flashes
* **`K6–K8`:** Animation Speed (`25%–200%`), Atmosphere Opacity (`0%–100%`), and **Camera Zoom** (`50%–200%`, centered at `100%`; `ALGORITHM` selects from all **28 global color palettes**).
* **Factory Presets (Flash slots `9–11` / BBS Preset panel; Bank 2 `OCT+` key `10` = *Late Night*):** *Late Night*, *Clown Show*, and *Cyber Bot* (pre-seeded into empty flash slots 9–11).

---

## 4. Browser-Based "Sister" (BBS) Guide

BBS runs directly in your browser (served gzipped from FM-1 B's flash with zero internet required) and renders synchronized 1080p/4K visuals while sharing lightweight telemetry with FM-1 (B).

### Capturing Audio in BBS
* **Mic / USB:** Select your USB audio interface or FM-1 (A). Echo cancellation, noise suppression, and auto-gain are disabled automatically; local monitor starts **OFF**.
* **System Audio:** Capture DAW or desktop audio via browser tab/screen audio sharing (`getDisplayMedia`). Monitor stays **OFF** by default to avoid double playback.
* **HTTP Wi-Fi Audio Note:** Browsers block `Mic / USB`, `System Audio`, and MP4 recording on plain `http://` LAN IPs (`192.168.x.x`). Use HTTPS + **USB WebMIDI**, or add `http://<FM-1-IP>` in `chrome://flags/#unsafely-treat-insecure-origin-as-secure` and relaunch Chrome.
* **Test Synth:** Built-in 8-bar evolving 120 BPM FM groove (kick, snare, hats, bass, bell arp & chords) so you can audition scenes, presets, and MP4 recording with zero external gear (local playback starts **ON**).
* **Monitor (`ON` / `OFF`):** Toggle local speaker playback inside BBS for any source (for example, mute **Test Synth** for silent visual testing, or enable monitoring to listen to a USB FM-1 directly through your computer).

### Graphics-Only Mode & Waveform Monitor
* Press **`O`**, click **Graphics Only [O]**, or press **`HOME`** on FM-1 (B) to hide all floating HUD panels for clean projection or screen capture.
* **To restore the UI:** press **`O`**, press **`Esc`**, press **`HOME`** on FM-1 (B), or **double-click / double-tap** the canvas.
* The **Waveform** section (between **Recording** and **Authoring**) displays live time-domain audio colored by peak level (**green** nominal, **amber** `-12 dBFS` to `-3 dBFS`, **red** clipping) and a dashed yellow **Auto-Record trigger threshold line** (toggleable via **Show**).
* **Tip:** Drag vertically directly on the waveform canvas (or use the threshold slider next to it) to set your exact Auto-Record trigger level in dBFS.

### BBS Keyboard Shortcuts (FM-1 Control Deck)
BBS groups workspace controls into **Audio Input**, **Connectivity**, **Recording**, **Waveform**, and **Authoring** cards at the top, with a full **FM-1 Control Deck** at the bottom mirroring every hardware control:

| Shortcut | FM-1 Control | Action |
| :--- | :--- | :--- |
| **`1`–`9`, `0`** | Black Keys `1–10` | Instant hot-select Scenes `1–10` |
| **`[` / `]`** | `PRESETS` | Previous / Next Scene |
| **`,` / `.`** | `ALGORITHM` | Previous / Next Color Palette |
| **`P`** | `SELECT` | Toggle Knob Page `1` (`K1–K4`) / Page `2` (`K5–K8`) |
| **`-` / `=`** | `MASTER` | Decrease / Increase Master audio sensitivity (`0%–200%`) |
| **`Q W E R T Y U I`** | White Keys `1–8` (`F3–F4`) | Momentary VJ Effects `1–8` (hold key or pad) |
| **`A S D F G H J`** | White Keys `9–15` (`G4–F5`) | Momentary VJ Effects `9–15` (hold key or pad) |
| **`Z` / `X` / `C` / `V`** | `FX` / `ENV` / `LFO` / `ARP` | Trails / Beat Punch / LFO Drift / Symmetry (`Off → 2X → 4X`) |
| **`B` / `Space` / `N`** | `SEQ` / `PLAY` / `REC` | Auto-Randomize (`8` Presets/Options/Colors combinations) / Freeze / Tap Tempo |
| **`;` / `'` / `\`** | `EDIT+SEQ` / `EDIT+PLAY` / `EDIT+REC` | Instant **Rand Opts** / **Rand Preset** / **Rand Colors** |
| **`M`** *(or hold `Shift`)* | `EDIT` | Switch `KNOB 1–4` to Global Settings (Brightness, Sync Delay, FFT Smooth, Cycle Bars) |
| **`K` / `O` / `L`** | `SAVE` / `HOME` / `GLO` | Push Preset to Flash / Toggle Graphics-Only / Open System & Wi-Fi panel |
| **`PgUp` / `PgDn`** | `OCT−` / `OCT+` | Switch Scene Bank `1` / `2` |
| **`?` / `Esc`** | Help / Close | Toggle User Guide / Exit Graphics-Only or close modals |

### Recording MP4 Video & Auto-Record (`IDLE → ARMED → RECORDING`)
BBS records **only `#viz-canvas`** (automatically rounded to even H.264 pixel dimensions) at **60 fps / 12 Mbps H.264 + 192 kbps AAC** using built-in WebCodecs MP4 muxing — HUD overlays and the corner waveform are never burned into your recording.
1. **Manual Recording:** Click **REC MP4** to start and click again to stop & download `vizardfm-<timestamp>.mp4`.
2. **Audio-Triggered Auto-Record:**
   * Click **ARM AUTO-REC** (`IDLE → ARMED`).
   * On the exact frame incoming audio crosses your threshold (default `-45 dBFS`), BBS automatically starts recording (`RECORDING`) and turns FM-1 (B)'s `REC` LED **solid red**.
   * Set **Silence Stop** to **`3s`** or **`5s`** to automatically finalize, download the take, and re-arm for the next track when audio drops below threshold.
3. **Long Sets (`Disk Stream`):** On desktop Chrome/Edge, click **Disk Stream** before recording to stream directly to disk (`showSaveFilePicker`) instead of holding the MP4 in browser RAM.

### Preset & Palette Designer
* Open **Preset** in the top bar to name your patch, choose a flash slot (`0–23`), pick a 3-stop custom RGB565 gradient palette, and click **Push 128B Preset to FM-1 (B)**.
* The preset is stored in FM-1 (B)'s CRC-protected SPI flash partition and immediately activated on hardware.

### Custom GLSL Shaders
* Open **Shader**, paste or edit any WebGL fragment shader, and click **Compile & Preview on TFT**.
* Available uniforms:
  * `uniform vec2 u_res;` — canvas resolution in pixels
  * `uniform float u_time;` — elapsed time in seconds
  * `uniform float u_rms;` — loudness (`0.0–1.0`)
  * `uniform float u_beat;` — onset pulse (`0.0–1.0`)
  * `uniform float u_bands[16];` — 16 frequency bands (`0.0–1.0`)
  * `uniform float u_knob1 .. u_knob8;` — live FM-1 (B) knobs (`0.0–1.0`)
* While Scene 10 (`Custom GLSL Shader`) is active, BBS automatically downsamples your shader to a 60×60 16-color indexed preview and streams it onto FM-1 (B)'s 240×240 TFT.

---

## 5. Troubleshooting

* **Can't reach `http://vizardfm.local`?** Hold `GLO` on FM-1 (B) to view the numeric IP address and scannable QR code. If your router is unavailable, FM-1 (B) automatically falls back to Wi-Fi hotspot **`VizardFM`** at `http://192.168.4.1`.
* **WebMIDI or WebCodecs unavailable?** Use a Chromium-based browser (Chrome, Edge, Brave) for full WebMIDI SysEx + WebCodecs H.264/AAC MP4 recording. Safari/Firefox still support Wi-Fi WebSocket visuals and HUD control.
* **Visuals feel slightly ahead or behind the speakers?** Hold **`EDIT` + turn `KNOB 2`** to dial in `0–250 ms` of Audio-to-Visual Sync Delay.
* **Mic / USB or System Audio blocked on `http://192.168.x.x`?** Browsers restrict `mediaDevices` on non-`localhost` HTTP origins. Open `chrome://flags/#unsafely-treat-insecure-origin-as-secure`, add `http://192.168.4.1` and your FM-1 LAN IP, enable, and relaunch Chrome — or use HTTPS BBS over **USB WebMIDI**.
* **No audio movement in Standalone Mode 1?** FM-1's USB-C port does not drive 5V VBUS — connect FM-1 (A) via a powered USB hub (or powered unit), check `GLO` for `UAC:`/`APKT:`, and turn **`MASTER`** above `50%`.
