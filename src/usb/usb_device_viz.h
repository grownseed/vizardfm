#ifndef FM1_USB_DEVICE_VIZ_H
#define FM1_USB_DEVICE_VIZ_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "../core/viz_frame.h"
#include "../core/protocol.h"

/*
 * USB Device Mode (Modes 2 & 3 + Wired USB-C to BBS)
 * Exposes composite UAC1 Audio Out + USB MIDI with Product String "Vizard".
 * Handles incoming WebMIDI SysEx telemetry/presets/shader-previews and
 * streams upstream hardware control events over MIDI CC + SysEx.
 */

typedef struct {
    void (*on_telemetry)(const viz_telemetry_pkt_t *pkt, void *ctx);
    void (*on_preset_push)(const viz_user_preset_t *preset, void *ctx);
    void (*on_preview_frame)(const uint8_t *raw_pkt, size_t len, void *ctx);
    void (*on_rec_state)(uint8_t rec_state, int8_t threshold_db, void *ctx);
    bool (*on_wifi_provision)(const char *ssid, const char *pass, void *ctx);
    void *ctx;
} usb_device_viz_cb_t;

#define USB_SYSEX_MAX_BUF 7200u /* Fits 80x80 preview SysEx (~7.4KB max 7-bit) */

typedef struct {
    bool                running;
    bool                in_sysex;
    size_t              sysex_len;
    uint8_t             sysex_buf[USB_SYSEX_MAX_BUF];
    uint8_t             decode_buf[USB_SYSEX_MAX_BUF];
    usb_device_viz_cb_t cb;
    uint32_t            rx_packets;
    uint32_t            rx_errors;
    uint32_t            tx_events;
} usb_device_viz_t;

bool usb_device_viz_start(usb_device_viz_t *dev, const usb_device_viz_cb_t *cb);
void usb_device_viz_stop(usb_device_viz_t *dev);

/* Feed raw MIDI bytes from USB endpoint (also directly callable by unit tests) */
void usb_device_viz_feed_midi(usb_device_viz_t *dev, const uint8_t *midi_bytes, size_t len);

/* Send upstream hardware control event over USB-C MIDI CC + SysEx */
bool usb_device_viz_send_ctrl(usb_device_viz_t *dev, const viz_ctrl_pkt_t *evt);

#endif /* FM1_USB_DEVICE_VIZ_H */
