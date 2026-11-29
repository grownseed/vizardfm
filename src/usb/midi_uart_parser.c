/* SPDX-License-Identifier: MPL-2.0 */
#include "midi_uart_parser.h"
#include <string.h>

static uint8_t midi_voice_data_len(uint8_t status) {
    /* Program Change (0xC0..0xCF) and Channel Pressure (0xD0..0xDF) take 1 data byte; all other voice msgs take 2. */
    return ((status & 0xE0u) == 0xC0u) ? 1u : 2u;
}

void viz_midi_uart_init(viz_midi_uart_parser_t *p, uint8_t cable) {
    if (!p) return;
    memset(p, 0, sizeof(*p));
    p->cable = (uint8_t)(cable & 0x0Fu);
}

void viz_midi_uart_reset(viz_midi_uart_parser_t *p) {
    if (!p) return;
    p->status   = 0;
    p->need     = 0;
    p->got      = 0;
    p->d0       = 0;
    p->in_sysex = 0;
}

void viz_midi_uart_feed_byte(viz_midi_uart_parser_t *p, uint8_t b, viz_midi_pkt_cb_t cb, void *ctx) {
    if (!p) return;
    p->bytes_rx++;

    /* System Real-Time (0xF8..0xFF): may appear anywhere without affecting running status or SysEx */
    if (b >= 0xF8u) {
        if (b == 0xF8u || b == 0xFAu || b == 0xFBu || b == 0xFCu) {
            uint32_t pkt = ((uint32_t)p->cable << 4) | 0x0Fu | ((uint32_t)b << 8);
            p->msgs_rx++;
            if (cb) cb(pkt, ctx);
        }
        return;
    }

    /* Status byte (0x80..0xF7) */
    if (b & 0x80u) {
        if (b == 0xF0u) {
            p->in_sysex = 1u;
            p->status   = 0;
            p->got      = 0;
            return;
        }
        if (b == 0xF7u) {
            p->in_sysex = 0;
            p->status   = 0;
            p->got      = 0;
            return;
        }
        if (b >= 0xF1u) {
            /* System Common cancels running status and SysEx */
            p->in_sysex = 0;
            p->status   = 0;
            p->got      = 0;
            return;
        }
        /* Channel Voice status (0x80..0xEF) */
        p->in_sysex = 0;
        p->status   = b;
        p->need     = midi_voice_data_len(b);
        p->got      = 0;
        return;
    }

    /* Data byte (0x00..0x7F) */
    if (p->in_sysex || p->status == 0) return;

    if (p->need == 2u && p->got == 0) {
        p->d0  = b;
        p->got = 1u;
        return;
    }

    uint8_t d1 = (p->need == 2u) ? p->d0 : b;
    uint8_t d2 = (p->need == 2u) ? b : 0u;
    p->got = 0; /* Keep p->status intact for running status */

    uint32_t cin = (uint32_t)(p->status >> 4);
    uint32_t pkt = ((uint32_t)p->cable << 4) | cin |
                   ((uint32_t)p->status << 8) |
                   ((uint32_t)d1 << 16) |
                   ((uint32_t)d2 << 24);
    p->msgs_rx++;
    if (cb) cb(pkt, ctx);
}

void viz_midi_uart_feed(viz_midi_uart_parser_t *p, const uint8_t *buf, size_t len, viz_midi_pkt_cb_t cb, void *ctx) {
    if (!p || !buf) return;
    for (size_t i = 0; i < len; i++) {
        viz_midi_uart_feed_byte(p, buf[i], cb, ctx);
    }
}
