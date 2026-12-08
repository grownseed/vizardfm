#ifndef FM1_HW_UI_H
#define FM1_HW_UI_H

#include <stdint.h>
#include <stdbool.h>
#include "../core/viz_frame.h"
#include "../core/protocol.h"
#include "../hal/hal.h"

typedef enum {
    UI_SCREEN_CANVAS = 0,  /* Full-screen visuals + transient 1.5s HUD arcs */
    UI_SCREEN_GLO_SYSTEM   /* Short-press GLO: settings menu, USB/Wi-Fi/BLE endpoints, QR codes */
} ui_screen_t;

typedef enum {
    GLO_ITEM_USB_ROLE   = 0, /* USB role: DEVICE (PC/BBS) <-> HOST (FM-1 A) */
    GLO_ITEM_MODE       = 0, /* Legacy alias for GLO_ITEM_USB_ROLE */
    GLO_ITEM_WIFI       = 1, /* Wi-Fi mode: OFF / SOFTAP / STA (independent of USB role) */
    GLO_ITEM_BLE        = 2, /* BLE-MIDI radio ON / OFF */
    GLO_ITEM_AUDIO_THRU = 3, /* Local speaker/headphone pass-through: OFF (MUTE) / ON (OUT) */
    GLO_ITEM_USB_ECO    = 4, /* Auto-off SoftAP after 30s on USB-C Device */
    GLO_ITEM_QR         = 5, /* Open QR code sub-view (USB / Wi-Fi URL / Join AP) */
    GLO_MENU_COUNT      = 6
} ui_glo_item_t;

typedef enum {
    HUD_NONE = 0,
    HUD_KNOB_ARC,
    HUD_SCENE_BANNER,
    HUD_PALETTE_BANNER,
    HUD_GLOBAL_PARAM,
    HUD_TOAST
} ui_hud_kind_t;

/* Callback invoked when hardware controls emit an upstream event for BBS */
typedef void (*ui_ctrl_emit_cb_t)(const viz_ctrl_pkt_t *evt, void *ctx);

/* Callback invoked when user presses SAVE or switches operating mode in GLO */
typedef struct {
    ui_ctrl_emit_cb_t on_ctrl_event;
    void (*on_save_preset)(uint8_t slot, void *ctx);
    bool (*on_load_preset)(uint8_t slot, viz_frame_t *frame, char *name_out, size_t name_cap, void *ctx);
    void (*on_mode_change_req)(fm1_op_mode_t new_mode, void *ctx);
    void (*on_usb_role_req)(bool host_mode, void *ctx);
    void (*on_wifi_mode_req)(uint8_t wifi_mode, void *ctx);
    void (*on_global_cfg_changed)(const viz_global_cfg_t *cfg, void *ctx);
    void (*on_draw_qr)(uint16_t *fb, int x, int y, int size, const char *url, void *ctx);
    void *ctx;
} hw_ui_callbacks_t;

typedef struct {
    ui_screen_t       screen;
    uint8_t           knob_page;        /* 0..1 (2-square indicator shows Page 1 / Page 2) */
    uint8_t           scene_bank;       /* 0..1 (OCT-/OCT+ switches Bank 1 scenes / Bank 2 flash presets) */
    uint16_t          preset_occupied_mask; /* Bits 0..9: occupied flash preset slots for Bank 2 LEDs */
    int8_t            active_preset_slot;   /* 0..9 last recalled/saved Bank 2 slot, or -1 */
    bool              save_slot_picked; /* True when a black key was tapped while holding SAVE */
    bool              low_bat_dimmed;   /* True when TFT brightness is auto-capped (<15% on battery) */
    uint16_t          prev_buttons;
    uint32_t          prev_keys;
    uint8_t           prev_master_pot;

    /* Active momentary + latched VJ stingers (bits 0..14 from white keys 1..15) */
    uint16_t          momentary_stingers;
    uint16_t          latched_stingers;
    uint16_t          stinger_mask;

    /* Tap tempo state (REC button) */
    uint32_t          tap_times_ms[4];
    uint8_t           tap_count;
    uint8_t           bpm;              /* 40..240 BPM */
    uint32_t          last_beat_ms;
    uint32_t          beat_count;
    bool              bbs_recording;
    bool              ext_clock_master; /* True while linked to BBS: BBS owns SEQ auto-randomize timer */    /* True when BBS MP4 recorder is RECORDING */
    uint8_t           auto_rand_mode;   /* viz_auto_rand_mode_t: 0..7 bitmask (Presets|Options|Colors) */
    uint32_t          rng_state;        /* Lightweight xorshift32 PRNG for auto-randomize */
    uint32_t          sel_flash_until_ms; /* Brief 250ms LED flash on SEL instant randomize */

    /* Transient 1.5s HUD overlay */
    ui_hud_kind_t     hud_kind;
    uint32_t          hud_expire_ms;
    uint8_t           hud_knob_idx;
    uint8_t           hud_val;
    char              hud_label[24];
    char              hud_sublabel[24];

    /* Network / System status displayed on GLO screen */
    fm1_op_mode_t     active_mode;
    bool              usb_host_mode;    /* false = USB Device (PC/BBS), true = USB Host (FM-1 A) */
    uint8_t           wifi_mode;        /* 0 = OFF, 1 = SOFTAP, 2 = STA */
    uint8_t           glo_sel;          /* Highlighted GLO settings row (0..GLO_MENU_COUNT-1) */
    bool              glo_qr_view;      /* true = QR code sub-view, false = Settings menu */
    uint8_t           glo_qr_kind;      /* 0 = USB 192.168.7.1, 1 = Wi-Fi URL, 2 = Join SoftAP */
    bool              wifi_auto_paused; /* true when USB Eco auto-paused SoftAP radio */
    char              status_url[48];
    char              status_net[32];

    /* Upstream event sequence counter */
    uint16_t          ctrl_seq;
    hw_ui_callbacks_t cb;
} hw_ui_t;

void hw_ui_init(hw_ui_t *ui, const hw_ui_callbacks_t *cb);

/* Process polled hardware inputs, mutating frame & global config and emitting upstream events */
void hw_ui_process_input(hw_ui_t *ui,
                         const hal_input_state_t *in,
                         viz_frame_t *frame,
                         viz_global_cfg_t *gcfg,
                         uint32_t now_ms);

/* Periodic tick (handles auto-scene SEQ bar cycling, beat LED pulse, HUD timeout) */
void hw_ui_tick(hw_ui_t *ui,
                viz_frame_t *frame,
                const viz_global_cfg_t *gcfg,
                uint32_t now_ms);

/* Update all 14 button LEDs + 27 key LEDs */
void hw_ui_update_leds(const hw_ui_t *ui, const viz_frame_t *frame, uint32_t now_ms);

/* Draw either transient 1.5s HUD overlay or GLO System/Network screen onto framebuffer */
void hw_ui_render_overlay(const hw_ui_t *ui,
                          uint16_t *fb,
                          const viz_frame_t *frame,
                          const viz_global_cfg_t *gcfg,
                          uint32_t now_ms);

void hw_ui_set_network_status(hw_ui_t *ui, fm1_op_mode_t mode, const char *net_info, const char *url);
void hw_ui_set_recording_state(hw_ui_t *ui, viz_frame_t *frame, bool recording);
void hw_ui_show_toast(hw_ui_t *ui, const char *title, const char *subtitle, uint32_t now_ms);

/* Map preset/scene index (0..9) -> black key index (0..26), or stinger index (0..14) -> white key index (0..26) */
uint8_t hw_ui_preset_key_index(uint8_t preset_idx);
uint8_t hw_ui_stinger_key_index(uint8_t stinger_idx);

#endif /* FM1_HW_UI_H */
