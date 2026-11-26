#ifndef FM1_VIZ_GFX_H
#define FM1_VIZ_GFX_H

#include <stdint.h>
#include <stdbool.h>
#include "../core/config.h"

/* Fast integer trigonometry: angle 0..255 = 0..2*pi, output -127..+127 */
int8_t   gfx_sin8(uint8_t angle);
int8_t   gfx_cos8(uint8_t angle);
/* High-res fixed-point Q12 sin/cos: angle 0..1023, output -4096..+4096 */
int16_t  gfx_sin10(uint16_t angle10);
int16_t  gfx_cos10(uint16_t angle10);

/* Framebuffer primitives (240x240 RGB565) */
void     gfx_clear(uint16_t *fb, uint16_t color);
void     gfx_fade(uint16_t *fb, uint8_t retain_0_255);
void     gfx_zoom_feedback(uint16_t *fb, uint16_t *scratch_row, uint8_t zoom_strength, uint8_t decay);
void     gfx_camera_zoom(uint16_t *fb, int cx, int cy, uint8_t zoom_param, uint16_t edge_top, uint16_t edge_bot);

static inline void gfx_put_pixel(uint16_t *fb, int x, int y, uint16_t color) {
    if ((unsigned)x < VIZ_DISP_WIDTH && (unsigned)y < VIZ_DISP_HEIGHT) {
        fb[y * VIZ_DISP_WIDTH + x] = color;
    }
}

void     gfx_put_pixel_add(uint16_t *fb, int x, int y, uint16_t color);
void     gfx_hline(uint16_t *fb, int x0, int x1, int y, uint16_t color);
void     gfx_vline(uint16_t *fb, int x, int y0, int y1, uint16_t color);
void     gfx_fill_rect(uint16_t *fb, int x, int y, int w, int h, uint16_t color);
void     gfx_draw_rect(uint16_t *fb, int x, int y, int w, int h, uint16_t color);
void     gfx_draw_line(uint16_t *fb, int x0, int y0, int x1, int y1, uint16_t color, bool additive);
void     gfx_draw_circle(uint16_t *fb, int cx, int cy, int r, uint16_t color, bool additive);
void     gfx_fill_circle(uint16_t *fb, int cx, int cy, int r, uint16_t color);
void     gfx_draw_diamond(uint16_t *fb, int cx, int cy, int rx, int ry, uint16_t color, bool additive);
void     gfx_draw_arc(uint16_t *fb, int cx, int cy, int r, int thickness,
                      int start_deg, int sweep_deg, uint16_t color);

/* Compact 5x7 ASCII bitmap font renderer */
void     gfx_draw_char(uint16_t *fb, int x, int y, char c, uint16_t color, uint8_t scale);
void     gfx_draw_text(uint16_t *fb, int x, int y, const char *str, uint16_t color, uint8_t scale);

#endif /* FM1_VIZ_GFX_H */
