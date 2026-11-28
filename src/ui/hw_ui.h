#ifndef FM1_HW_UI_H
#define FM1_HW_UI_H

#include <stdint.h>
#include <stdbool.h>
#include "../core/viz_frame.h"
#include "../core/protocol.h"
#include "../hal/hal.h"

typedef enum {
    UI_SCREEN_CANVAS = 0,  /* Full-screen visuals + transient 1.5s HUD arcs */
    UI_SCREEN_GLO_SYSTEM   /* Long-press GLO: Wi-Fi status, IP/mDNS, QR code, mode switcher */
} ui_screen_t;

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
    void (*on_global_cfg_changed)(const viz_global_cfg_t *cfg, void *ctx);
    void (*on_draw_qr)(uint16_t *fb, int x, int y, int size, const char *url, void *ctx);
    void *ctx;
} hw_ui_callbacks_t;

typedef struct {
    ui_screen_t       screen;
    uint8_t           knob_page;        /* 0..1 (2-square indicator shows Page 1 / Page 2) */
    uint8_t           scene_bank;       /* 0..1 (OCT-/OCT+ switches Bank 1 scenes / Bank 2 flash presets) */
    uint16_t          prev_buttons;
    uint32_t          prev_keys;
    uint8_t           prev_master_pot;
    uint32_t          glo_press_ms;
    bool              glo_long_fired;

    /* Active momentary VJ stingers (bits 0..14 from white keys 1..15) */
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

    /* Transient 1.5s HUD overlay */
    ui_hud_kind_t     hud_kind;
    uint32_t          hud_expire_ms;
    uint8_t           hud_knob_idx;
    uint8_t           hud_val;
    char              hud_label[24];
    char              hud_sublabel[24];

    /* Network / System status displayed on GLO screen */
    fm1_op_mode_t     active_mode;
    bool              glo_qr_url_mode;  /* In SoftAP: false = WIFI: join QR, true = http://192.168.4.1 URL QR */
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
