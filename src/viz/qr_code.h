#ifndef FM1_QR_CODE_H
#define FM1_QR_CODE_H

#include <stdint.h>
#include <stdbool.h>

/*
 * Pure-C Zero-Malloc QR Code Generator (Version 2: 25x25 / Version 3: 29x29, ECC-L)
 * Supports URLs up to 53 ASCII bytes (e.g. "http://fm1-viz.local", "http://192.168.4.1")
 * and renders crisp scannable modules onto the 240x240 RGB565 framebuffer.
 */

#define QR_MAX_SIZE 29u

typedef struct {
    uint8_t size; /* 25 (V2) or 29 (V3) */
    uint8_t modules[QR_MAX_SIZE][QR_MAX_SIZE]; /* 0 = white, 1 = black */
} qr_matrix_t;

bool qr_encode_text(const char *text, qr_matrix_t *out);
void qr_render_fb(const qr_matrix_t *qr, uint16_t *fb, int x, int y, int box_px,
                  uint16_t fg_rgb565, uint16_t bg_rgb565);

#endif /* FM1_QR_CODE_H */
