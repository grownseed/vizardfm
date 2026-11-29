/* SPDX-License-Identifier: MPL-2.0
 * VizardFM 3.5 mm TRS UART MIDI 1.0 Byte-Stream Parser
 *
 * Parses raw 31,250-baud MIDI 1.0 bytes (from FM-1 UART1 DMA or host tests)
 * into 4-byte USB-MIDI 1.0 CIN packets on a configurable cable number.
 * Supports running status, interleaved real-time messages (Clock/Start/Continue/Stop),
 * 1-byte and 2-byte channel voice messages, and cleanly ignores SysEx / system common.
 */
#ifndef VIZ_MIDI_UART_PARSER_H
#define VIZ_MIDI_UART_PARSER_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*viz_midi_pkt_cb_t)(uint32_t usb_midi_pkt, void *ctx);

typedef struct {
    uint8_t  cable;       /* USB-MIDI cable nibble (e.g. 1 for TRS MIDI, 2 for BLE MIDI) */
    uint8_t  status;      /* Active running status (0x80..0xEF), 0 if none */
    uint8_t  need;        /* Expected data bytes (1 or 2) */
    uint8_t  got;         /* Received data bytes so far (0 or 1) */
    uint8_t  d0;          /* First data byte */
    uint8_t  in_sysex;    /* Non-zero while skipping SysEx (0xF0..0xF7) */
    uint32_t bytes_rx;
    uint32_t msgs_rx;
    uint32_t drops;
} viz_midi_uart_parser_t;

void viz_midi_uart_init(viz_midi_uart_parser_t *p, uint8_t cable);
void viz_midi_uart_reset(viz_midi_uart_parser_t *p);
void viz_midi_uart_feed_byte(viz_midi_uart_parser_t *p, uint8_t b, viz_midi_pkt_cb_t cb, void *ctx);
void viz_midi_uart_feed(viz_midi_uart_parser_t *p, const uint8_t *buf, size_t len, viz_midi_pkt_cb_t cb, void *ctx);

#ifdef __cplusplus
}
#endif

#endif /* VIZ_MIDI_UART_PARSER_H */
