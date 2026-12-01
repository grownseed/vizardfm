#include "usb_device_viz.h"
#include "../hal/hal.h"
#include <string.h>

static void dispatch_decoded_packet(usb_device_viz_t *dev, const uint8_t *raw, size_t len) {
    if (len < 4u || raw[0] != VIZ_PKT_MAGIC_0 || raw[1] != VIZ_PKT_MAGIC_1 ||
        raw[2] != VIZ_PKT_VERSION) {
        dev->rx_errors++;
        return;
    }

    switch ((viz_pkt_type_t)raw[3]) {
    case VIZ_PKT_TELEMETRY: {
        viz_telemetry_pkt_t pkt;
        if (viz_proto_validate_telemetry(raw, len, &pkt)) {
            dev->rx_packets++;
            if (dev->cb.on_telemetry) dev->cb.on_telemetry(&pkt, dev->cb.ctx);
        } else {
            dev->rx_errors++;
        }
        break;
    }
    case VIZ_PKT_PRESET_PUSH: {
        viz_user_preset_t preset;
        if (viz_proto_validate_preset(raw, len, &preset)) {
            dev->rx_packets++;
            if (dev->cb.on_preset_push) dev->cb.on_preset_push(&preset, dev->cb.ctx);
        } else {
            dev->rx_errors++;
        }
        break;
    }
    case VIZ_PKT_PREVIEW_FRAME:
        dev->rx_packets++;
        if (dev->cb.on_preview_frame) dev->cb.on_preview_frame(raw, len, dev->cb.ctx);
        break;
    case VIZ_PKT_REC_STATE:
        if (len >= 6u) {
            dev->rx_packets++;
            if (dev->cb.on_rec_state) dev->cb.on_rec_state(raw[4], (int8_t)raw[5], dev->cb.ctx);
        } else {
            dev->rx_errors++;
        }
        break;
    case VIZ_PKT_WIFI_PROVISION: {
        char ssid[33], pass[64];
        if (viz_proto_parse_wifi_creds(raw, len, ssid, sizeof(ssid), pass, sizeof(pass))) {
            dev->rx_packets++;
            if (dev->cb.on_wifi_provision) dev->cb.on_wifi_provision(ssid, pass, dev->cb.ctx);
        } else {
            dev->rx_errors++;
        }
        break;
    }
    default:
        dev->rx_errors++;
        break;
    }
}

static void on_hal_midi_rx(const uint8_t *midi_bytes, size_t len, void *ctx) {
    usb_device_viz_feed_midi((usb_device_viz_t *)ctx, midi_bytes, len);
}

bool usb_device_viz_start(usb_device_viz_t *dev, const usb_device_viz_cb_t *cb) {
    if (!dev) return false;
    memset(dev, 0, sizeof(*dev));
    if (cb) dev->cb = *cb;
    if (!hal_usb_device_start(FM1_VIZ_PRODUCT_STRING, on_hal_midi_rx, dev)) {
        return false;
    }
    dev->running = true;
    return true;
}

void usb_device_viz_stop(usb_device_viz_t *dev) {
    if (!dev || !dev->running) return;
    hal_usb_device_stop();
    dev->running = false;
    dev->in_sysex = false;
    dev->sysex_len = 0;
}

void usb_device_viz_feed_midi(usb_device_viz_t *dev, const uint8_t *midi_bytes, size_t len) {
    if (!dev || !midi_bytes) return;

    for (size_t i = 0; i < len; i++) {
        uint8_t b = midi_bytes[i];

        /* Ignore real-time single-byte MIDI clock/sensing inside SysEx */
        if (b >= 0xF8u) continue;

        if (b == VIZ_SYSEX_START) {
            dev->in_sysex = true;
            dev->sysex_len = 0;
            dev->sysex_buf[dev->sysex_len++] = b;
            continue;
        }

        if (dev->in_sysex) {
            if (dev->sysex_len < sizeof(dev->sysex_buf)) {
                dev->sysex_buf[dev->sysex_len++] = b;
            } else {
                dev->in_sysex = false;
                dev->sysex_len = 0;
                dev->rx_errors++;
                continue;
            }

            if (b == VIZ_SYSEX_END) {
                dev->in_sysex = false;
                size_t raw_len = viz_sysex_decode(dev->sysex_buf, dev->sysex_len,
                                                  dev->decode_buf, sizeof(dev->decode_buf));
                if (raw_len > 0) {
                    dispatch_decoded_packet(dev, dev->decode_buf, raw_len);
                } else {
                    dev->rx_errors++;
                }
                dev->sysex_len = 0;
            }
        }
    }
}

bool usb_device_viz_send_ctrl(usb_device_viz_t *dev, const viz_ctrl_pkt_t *evt) {
    if (!dev || !dev->running || !evt) return false;

    /* 1. Send standard MIDI CC / Note message for zero-overhead DAW/BBS sync */
    uint8_t midi3[3] = { (uint8_t)(0xB0u | VIZ_MIDI_CH), 0, (uint8_t)(evt->val >> 1) };
    bool send_cc = true;

    switch ((viz_ctrl_subtype_t)evt->subtype) {
    case VIZ_CTRL_KNOB:
        midi3[1] = (uint8_t)(VIZ_MIDI_CC_KNOB_BASE + (evt->id & 7u));
        break;
    case VIZ_CTRL_SCENE:
        midi3[1] = VIZ_MIDI_CC_SCENE;
        midi3[2] = (uint8_t)(evt->val & 0x7Fu);
        break;
    case VIZ_CTRL_PALETTE:
        midi3[1] = VIZ_MIDI_CC_PALETTE;
        midi3[2] = (uint8_t)(evt->val & 0x7Fu);
        break;
    case VIZ_CTRL_FLAGS:
        midi3[1] = VIZ_MIDI_CC_FLAGS;
        midi3[2] = (uint8_t)(evt->val & 0x7Fu);
        break;
    case VIZ_CTRL_MASTER_GAIN:
        midi3[1] = VIZ_MIDI_CC_MASTER;
        break;
    case VIZ_CTRL_GRAPHICS_ONLY:
        midi3[1] = VIZ_MIDI_CC_GRAPHICS;
        midi3[2] = 127u;
        break;
    case VIZ_CTRL_TAP_TEMPO:
        midi3[1] = VIZ_MIDI_CC_TAP_TEMPO;
        midi3[2] = (uint8_t)(evt->val & 0x7Fu);
        break;
    case VIZ_CTRL_STINGER:
        midi3[0] = (uint8_t)((evt->val ? 0x90u : 0x80u) | VIZ_MIDI_CH);
        midi3[1] = (uint8_t)(FM1_KEY_MIDI_BASE + FM1_LOWER_KEYS_COUNT + evt->id);
        midi3[2] = evt->val ? 127u : 0u;
        break;
    default:
        send_cc = false;
        break;
    }

    if (send_cc) {
        hal_usb_device_midi_send(midi3, 3);
    }

    /* 2. Also send exact 8-bit lossless SysEx control packet for full-precision sync */
    uint8_t sysex[32];
    size_t slen = viz_sysex_encode((const uint8_t *)evt, sizeof(*evt), sysex, sizeof(sysex));
    if (slen > 0 && hal_usb_device_midi_send(sysex, slen)) {
        dev->tx_events++;
        return true;
    }
    return false;
}
