#ifndef FM1_VIZ_CONFIG_H
#define FM1_VIZ_CONFIG_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/* Target identification */
#define FM1_VIZ_VERSION_MAJOR   1
#define FM1_VIZ_VERSION_MINOR   0
#define FM1_VIZ_VERSION_PATCH   0
#ifndef FM1_VIZ_VERSION_STR
#define FM1_VIZ_VERSION_STR     "1.0.0"
#endif
#define FM1_VIZ_PRODUCT_STRING  "VizardFM"
#define FM1_VIZ_MDNS_HOSTNAME   "vizardfm"
#define FM1_VIZ_SOFTAP_SSID     "VizardFM"
#define FM1_VIZ_SOFTAP_PASS     "VIZARDFM"
#define FM1_VIZ_SOFTAP_IP       "192.168.4.1"
#define FM1_VIZ_HTTP_PORT       80

/* Display geometry: 240x240 RGB565 ST7789 SPI TFT */
#define VIZ_DISP_WIDTH          240
#define VIZ_DISP_HEIGHT         240
#define VIZ_DISP_PIXELS         (VIZ_DISP_WIDTH * VIZ_DISP_HEIGHT)
#define VIZ_DISP_FB_BYTES       (VIZ_DISP_PIXELS * 2)

/* Custom browser shader preview frame max dimensions (60x60 or 80x80 indexed) */
#define VIZ_PREVIEW_MAX_DIM     80
#define VIZ_PREVIEW_MAX_PIXELS  (VIZ_PREVIEW_MAX_DIM * VIZ_PREVIEW_MAX_DIM)
#define VIZ_PREVIEW_PALETTE_MAX 64

/* Hardware control counts (M-VAVE FM-1) */
#define FM1_NUM_ENCODERS        7
#define FM1_NUM_BUTTONS         14
#define FM1_NUM_KEYS            27
#define FM1_LOWER_KEYS_COUNT    12  /* F3..E4: scene hot-select */
#define FM1_UPPER_KEYS_COUNT    15  /* F4..G5: momentary VJ stingers */
#define FM1_KEY_MIDI_BASE       53  /* F3 = MIDI 53, G5 = MIDI 79 */

/* Timing & frame rates */
#define VIZ_TARGET_FPS          60
#define VIZ_FRAME_PERIOD_MS     16
#define VIZ_HUD_TIMEOUT_MS      1500
#define VIZ_WIFI_STA_TIMEOUT_MS 5000
#define VIZ_SYNC_DELAY_MAX_MS   250

/* Scene / palette / preset capacities */
#define VIZ_BUILTIN_SCENES      9
#define VIZ_SCENE_LOGO          0   /* Audio-reactive D3 VizardFM logo hat bar visualizer */
#define VIZ_SCENE_HORIZON       6   /* Composable 5-layer horizontal retro-phosphor parallax world */
#define VIZ_SCENE_ZENITH        7   /* Composable 5-layer top-down vertical scrolling aerial world */
#define VIZ_SCENE_TALKING_HEAD  8   /* Composable 5-layer broadcast host / desk / ad / backdrop / atmo */
#define VIZ_SCENE_BBS_PREVIEW   9   /* Dedicated slot for browser custom shader preview */
#define VIZ_MAX_SCENES          24  /* 2 banks of 12 scenes */
#define VIZ_BUILTIN_PALETTES    28
#define VIZ_MAX_USER_PRESETS    24
#define VIZ_FACTORY_PRESETS     12
#define VIZ_MAX_PALETTES        40

/* Audio / DSP constants */
#define VIZ_AUDIO_SAMPLE_RATE   48000
#define VIZ_FFT_SIZE            256
#define VIZ_FFT_LOG2            8
#define VIZ_NUM_BANDS           16

/* Compile-time target platform default */
#if !defined(FM1_TARGET_WL82) && !defined(FM1_TARGET_HOST) && !defined(FM1_TARGET_FM1_BAREMETAL)
#define FM1_TARGET_HOST 1
#endif

#endif /* FM1_VIZ_CONFIG_H */
