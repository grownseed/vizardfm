#ifndef FM1_VIZ_APP_H
#define FM1_VIZ_APP_H

#include <stdint.h>
#include <stdbool.h>
#include "../core/viz_frame.h"
#include "../viz/renderer.h"
#include "../viz/qr_code.h"
#include "../ui/hw_ui.h"
#include "../dsp/audio_fft.h"
#include "../usb/usb_device_viz.h"
#include "../usb/usb_host_fm1.h"
#include "../net/wifi_manager.h"
#include "../net/http_ws_server.h"
#include "../storage/flash_store.h"

typedef struct {
    fm1_op_mode_t       mode;
    fm1_stored_config_t config;
    viz_frame_t         frame;
    viz_renderer_t      renderer;
    hw_ui_t             ui;
    audio_fft_t         dsp;
    usb_device_viz_t    usb_dev;
    usb_host_fm1_t      usb_host;
    wifi_manager_t      wifi;
    net_server_t        net_srv;
    uint16_t            http_port;
    bool                enable_dac_passthrough;
    uint32_t            last_ext_telemetry_ms;
    uint32_t            last_local_fft_frames;
    uint32_t            last_local_audio_ms;
    uint32_t            last_sync_push_ms;
    uint32_t            pending_sta_connect_ms;
    uint16_t            ext_stinger_mask;

    /* Cached QR code for GLO screen */
    qr_matrix_t         qr_cache;
    char                qr_cached_url[48];

    /* External musical MIDI (3.5 mm TRS MIDI IN, BLE MIDI, USB MIDI) clock & telemetry */
    uint32_t            ext_midi_clock_ticks;
    uint32_t            ext_midi_last_clock_ms;
    uint32_t            ext_midi_msgs;

    /* 2.0s Startup boot splash (skippable on any button/key press) */
    bool                splash_active;
    bool                splash_started;
    uint32_t            splash_start_ms;
    uint16_t            splash_prev_buttons;
    uint32_t            splash_prev_keys;

    /* Wireless power management & decoupled USB role / Wi-Fi state */
    bool                usb_host_mode;      /* false = USB Device (PC/BBS), true = USB Host (FM-1 A) */
    uint8_t             wifi_mode;          /* 0 = OFF, 1 = SOFTAP, 2 = STA */
    hal_wifi_state_t    last_wifi_state;    /* Tracks async STA transitions for UI sync & toast */
    uint32_t            boot_ms;
    bool                wifi_auto_paused;
    uint32_t            usb_active_since_ms;
    bool                prev_wifi_enabled;
    bool                prev_ble_enabled;
    bool                prev_wifi_usb_auto_off;
    bool                prev_audio_thru;

    /* Upstream FM-1 -> BBS live audio telemetry streaming (~20 Hz when FM-1 has local audio) */
    uint32_t            last_bbs_audio_ms;
    uint32_t            last_tx_audio_ms;
    uint16_t            tx_telem_seq;

    /* Bidirectional BLE-MIDI SysEx reassembly (works in both USB Device and USB Host modes) */
    bool                ble_in_sysex;
    uint16_t            ble_sysex_len;
    uint8_t             ble_sysex_buf[256];
} fm1_viz_app_t;

bool fm1_viz_app_init(fm1_viz_app_t *app, uint16_t http_port, bool dac_passthrough);
bool fm1_viz_app_set_usb_role(fm1_viz_app_t *app, bool host_mode);
bool fm1_viz_app_set_wifi_mode(fm1_viz_app_t *app, uint8_t target_wifi_mode);
bool fm1_viz_app_switch_mode(fm1_viz_app_t *app, fm1_op_mode_t target_mode);
void fm1_viz_app_on_ext_midi(fm1_viz_app_t *app, const uint8_t *midi_bytes, size_t len, uint32_t now_ms);
void fm1_viz_app_on_ble_sysex(fm1_viz_app_t *app, const uint8_t *midi_bytes, size_t len);
void fm1_viz_app_step(fm1_viz_app_t *app, uint32_t now_ms);
void fm1_viz_app_shutdown(fm1_viz_app_t *app);

#endif /* FM1_VIZ_APP_H */
