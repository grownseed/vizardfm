#ifndef FM1_VIZ_FRAME_H
#define FM1_VIZ_FRAME_H

#include <stdint.h>
#include <stdbool.h>
#include "config.h"

/*
 * Unified Internal Pipeline Telemetry Structure (specs.md Section 3).
 * Exact binary layout shared by local DSP, WebSocket telemetry, and WebMIDI SysEx.
 */
typedef struct {
    uint8_t bands[16];   /* 0-255 frequency band energy */
    uint8_t rms;         /* Overall loudness */
    uint8_t beat_pulse;  /* Onset / transient trigger */
    uint8_t scene_id;    /* Active visualizer scene index */
    uint8_t palette_id;  /* Active color palette index */
    uint8_t params[8];   /* Current values across 2 pages of KNOB 1-4 */
    uint8_t flags;       /* Bitmask: FX trails, beat punch, LFO drift, symmetry, freeze */
} viz_frame_t;

/* viz_frame_t.flags bit definitions */
#define VIZ_FLAG_FX_TRAILS      (1u << 0)  /* Frame-buffer feedback / trails */
#define VIZ_FLAG_BEAT_PUNCH     (1u << 1)  /* Transient/beat punch vs smooth RMS */
#define VIZ_FLAG_LFO_DRIFT      (1u << 2)  /* Autonomous drift / auto-morph */
#define VIZ_FLAG_SYM_SHIFT      3u
#define VIZ_FLAG_SYM_MASK       (3u << VIZ_FLAG_SYM_SHIFT) /* 0=Off, 1=2-way, 2=4-way */
#define VIZ_FLAG_FREEZE         (1u << 5)  /* Freeze / pause frame */
#define VIZ_FLAG_SEQ_AUTO       (1u << 6)  /* Auto-scene cycling on bar intervals */
#define VIZ_FLAG_REC_ACTIVE     (1u << 7)  /* BBS MP4 recording active */

typedef enum {
    VIZ_SYM_OFF  = 0,
    VIZ_SYM_2WAY = 1,
    VIZ_SYM_4WAY = 2
} viz_symmetry_t;

static inline viz_symmetry_t viz_frame_get_symmetry(const viz_frame_t *f) {
    uint8_t v = (uint8_t)((f->flags & VIZ_FLAG_SYM_MASK) >> VIZ_FLAG_SYM_SHIFT);
    return (v <= VIZ_SYM_4WAY) ? (viz_symmetry_t)v : VIZ_SYM_OFF;
}

static inline void viz_frame_set_symmetry(viz_frame_t *f, viz_symmetry_t sym) {
    f->flags = (uint8_t)((f->flags & ~VIZ_FLAG_SYM_MASK) |
                         (((uint8_t)sym & 3u) << VIZ_FLAG_SYM_SHIFT));
}

/* Momentary VJ stinger bitmask (upper 15 keys F4..G5) */
#define VIZ_STINGER_INVERT          (1u << 0)  /* Color invert */
#define VIZ_STINGER_PHOSPHOR_FLASH  (1u << 1)  /* Phosphor white/green strobe */
#define VIZ_STINGER_ZOOM_BURST      (1u << 2)  /* Radial zoom burst */
#define VIZ_STINGER_SCANLINE_GLITCH (1u << 3)  /* Horizontal scanline tear */
#define VIZ_STINGER_CAMERA_SPIN     (1u << 4)  /* 90/180 deg spin/mirror flip */
#define VIZ_STINGER_STROBE_BLACK    (1u << 5)  /* Blackout stutter */
#define VIZ_STINGER_SOLARIZE        (1u << 6)  /* Solarization LUT fold */
#define VIZ_STINGER_PIXELATE        (1u << 7)  /* 4x4 mosaic pixelate */
#define VIZ_STINGER_RGB_SPLIT       (1u << 8)  /* Chromatic channel offset */
#define VIZ_STINGER_MIRROR_X        (1u << 9)  /* Momentary horizontal flip */
#define VIZ_STINGER_MIRROR_Y        (1u << 10) /* Momentary vertical flip */
#define VIZ_STINGER_TRAIL_MAX       (1u << 11) /* Infinite feedback smear */
#define VIZ_STINGER_WHITE_NOISE     (1u << 12) /* CRT snow static burst */
#define VIZ_STINGER_HUE_ROTATE      (1u << 13) /* Fast palette shift */
#define VIZ_STINGER_BEAT_DROP       (1u << 14) /* Synthetic full beat pulse */

/* Operating modes (mutually exclusive: USB Host vs Wi-Fi; sequential STA -> SoftAP) */
typedef enum {
    FM1_MODE_USB_HOST_STANDALONE = 0, /* Mode 1: FM-1 A -> FM-1 B over passive USB-C */
    FM1_MODE_WIFI_STA            = 1, /* Mode 2: Wi-Fi Client + USB Device */
    FM1_MODE_WIFI_SOFTAP         = 2  /* Mode 3: Wi-Fi Hotspot fallback + USB Device */
} fm1_op_mode_t;

typedef enum {
    VIZ_AUTO_OFF             = 0, /* Manual control */
    VIZ_AUTO_PRESETS         = 1, /* Bit 0: Randomly switch scenes / presets */
    VIZ_AUTO_OPTIONS         = 2, /* Bit 1: Randomly mutate options within active scene */
    VIZ_AUTO_PRESETS_OPTIONS = 3, /* Presets + Options */
    VIZ_AUTO_COLORS          = 4, /* Bit 2: Randomly switch color palette (ALGO) */
    VIZ_AUTO_PRESETS_COLORS  = 5, /* Presets + Colors */
    VIZ_AUTO_OPTIONS_COLORS  = 6, /* Options + Colors */
    VIZ_AUTO_ALL             = 7  /* Presets + Options + Colors */
} viz_auto_rand_mode_t;

/* Global editable parameters (EDIT + KNOB 1-4 & GLO radio power settings) */
typedef struct {
    uint8_t tft_brightness;     /* 10..255 */
    uint8_t sync_delay_ms;      /* 0..250 ms */
    uint8_t fft_smoothing;      /* 0..255 (0=instant, 240=very smooth) */
    uint8_t auto_cycle_bars;    /* 1..32 bars */
    uint8_t master_gain;        /* 0..255 maps to 0%..200% */
    uint8_t preferred_mode;     /* 0=Auto, 1=USB Host, 2=STA, 3=SoftAP */
    uint8_t auto_rand_mode;     /* viz_auto_rand_mode_t: 0..7 bitmask (Presets|Options|Colors) */
    uint8_t wifi_enabled;       /* 0=Wi-Fi RF off (wired/eco), 1=Wi-Fi enabled */
    uint8_t ble_enabled;        /* 0=BLE-MIDI off, 1=BLE-MIDI peripheral enabled */
    uint8_t wifi_usb_auto_off;  /* 1=Auto-pause SoftAP after 30s when USB-C BBS active & 0 Wi-Fi clients */
    uint8_t audio_thru;         /* 0=Mute FM-1 speaker/headphone pass-through (default), 1=Pass-through ON */
    uint8_t boot_preset_slot;   /* 0xFF=default Vizard Hat, 0..23=auto-load saved preset slot on boot */
} viz_global_cfg_t;

/* Indexed-color preview buffer for custom browser shaders (60x60 or 80x80) */
typedef struct {
    uint8_t  width;
    uint8_t  height;
    uint8_t  palette_size;
    uint8_t  active;
    uint32_t last_rx_ms;
    uint16_t palette_rgb565[VIZ_PREVIEW_PALETTE_MAX];
    uint8_t  pixels[VIZ_PREVIEW_MAX_PIXELS];
} viz_preview_buf_t;

/* ~128-byte User Preset structure stored in SPI flash and pushed from BBS */
typedef struct {
    uint32_t magic;             /* 'FM1P' = 0x50314D46 */
    uint8_t  version;           /* 1 */
    uint8_t  slot_id;           /* 0..23 */
    uint8_t  scene_id;          /* Base scene engine */
    uint8_t  palette_id;        /* Built-in or custom (0x80 = inline palette) */
    uint8_t  params[8];         /* 2 pages of KNOB 1-4 */
    uint8_t  flags;             /* Initial viz_frame_t flags */
    uint8_t  lfo_rate;          /* LFO speed 0..255 */
    uint8_t  lfo_depth;         /* LFO depth 0..255 */
    uint8_t  lfo_target_mask;   /* Which params LFO modulates */
    uint8_t  param_map[8];      /* Parameter curve / mapping indices */
    uint8_t  mod_curve[8];      /* 8-point reactivity modulation curve */
    uint16_t custom_pal[16];    /* 16-entry RGB565 custom palette (32 bytes) */
    char     name[24];          /* Null-terminated ASCII preset name */
    uint8_t  reserved[34];      /* Reserved for future expansion -> total 128 bytes */
    uint16_t crc16;             /* CRC-16/CCITT over first 126 bytes */
} viz_user_preset_t;

#define VIZ_USER_PRESET_MAGIC   0x50314D46u
#define VIZ_USER_PRESET_SIZE    128u

/* Compile-time size verification (16+1+1+1+1+8+1 = 29 bytes) */
typedef char viz_assert_frame_size[(sizeof(viz_frame_t) == 29) ? 1 : -1];
typedef char viz_assert_preset_size[(sizeof(viz_user_preset_t) == 128) ? 1 : -1];

/* Initialize viz_frame_t with sensible defaults */
static inline void viz_frame_init(viz_frame_t *f) {
    for (int i = 0; i < 16; i++) f->bands[i] = 0;
    f->rms = 0;
    f->beat_pulse = 0;
    f->scene_id = 0;
    f->palette_id = 0;
    f->params[0] = 128;
    f->params[1] = 128;
    f->params[2] = 96;
    f->params[3] = 160;
    f->params[4] = 128;
    f->params[5] = 128;
    f->params[6] = 64;
    f->params[7] = 128;
    f->flags = VIZ_FLAG_FX_TRAILS | VIZ_FLAG_BEAT_PUNCH;
}

#endif /* FM1_VIZ_FRAME_H */
