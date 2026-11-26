#include "gfx.h"
#include "palettes.h"
#include <stdlib.h>
#include <string.h>

/* Quarter-wave sine LUT (65 entries, 0..pi/2, amplitude 4096) */
static const int16_t k_sin_q12[65] = {
       0,  100,  201,  301,  401,  501,  601,  700,
     799,  897,  995, 1092, 1189, 1285, 1380, 1474,
    1567, 1660, 1751, 1842, 1931, 2019, 2106, 2191,
    2275, 2358, 2440, 2519, 2598, 2675, 2750, 2823,
    2896, 2966, 3035, 3102, 3166, 3229, 3290, 3349,
    3406, 3461, 3513, 3564, 3612, 3659, 3703, 3745,
    3784, 3822, 3857, 3889, 3920, 3948, 3973, 3996,
    4017, 4036, 4052, 4065, 4076, 4085, 4091, 4094,
    4096
};

int16_t gfx_sin10(uint16_t angle10) {
    uint16_t a = angle10 & 1023u;
    uint16_t q = a >> 8;
    uint16_t pos = a & 255u;
    if (q & 1u) pos = 256u - pos;
    uint16_t idx = pos >> 2;
    uint16_t frac = pos & 3u;
    int32_t v0 = k_sin_q12[idx];
    int32_t v1 = (idx < 64u) ? k_sin_q12[idx + 1u] : 4096;
    int32_t val = v0 + (((v1 - v0) * (int32_t)frac) >> 2);
    return (q >= 2u) ? (int16_t)(-val) : (int16_t)val;
}

int16_t gfx_cos10(uint16_t angle10) {
    return gfx_sin10((uint16_t)(angle10 + 256u));
}

int8_t gfx_sin8(uint8_t angle) {
    int16_t s = gfx_sin10((uint16_t)angle << 2);
    int32_t v = (s * 127) >> 12;
    if (v > 127) v = 127;
    if (v < -127) v = -127;
    return (int8_t)v;
}

int8_t gfx_cos8(uint8_t angle) {
    return gfx_sin8((uint8_t)(angle + 64u));
}

void gfx_clear(uint16_t *fb, uint16_t color) {
    if (color == 0) {
        memset(fb, 0, VIZ_DISP_FB_BYTES);
        return;
    }
    for (int i = 0; i < VIZ_DISP_PIXELS; i++) {
        fb[i] = color;
    }
}

void gfx_fade(uint16_t *fb, uint8_t retain_0_255) {
    for (int i = 0; i < VIZ_DISP_PIXELS; i++) {
        uint16_t c = fb[i];
        if (c) fb[i] = rgb565_scale(c, retain_0_255);
    }
}

/*
 * In-place radial zoom-out feedback without needing a second full 115KB framebuffer!
 * Traverses quadrants from outer edges inward toward the center so pixels are read
 * before being overwritten, keeping SRAM tiny on AC7911B.
 */
void gfx_zoom_feedback(uint16_t *fb, uint16_t *scratch_row, uint8_t zoom_strength, uint8_t decay) {
    (void)scratch_row;
    /* scale_fp in Q8: 256 = 1.0x, 240..254 = subtle outward zoom */
    int32_t scale = 256 - (int32_t)(zoom_strength >> 4);
    if (scale < 224) scale = 224;
    const int cx = VIZ_DISP_WIDTH / 2;
    const int cy = VIZ_DISP_HEIGHT / 2;

    /* Top-left quadrant: y 0..cy-1, x 0..cx-1 (outer to inner) */
    for (int y = 0; y < cy; y++) {
        int sy = cy + (((y - cy) * scale) >> 8);
        if (sy < 0) sy = 0;
        if (sy >= VIZ_DISP_HEIGHT) sy = VIZ_DISP_HEIGHT - 1;
        uint16_t *dst = fb + y * VIZ_DISP_WIDTH;
        const uint16_t *src = fb + sy * VIZ_DISP_WIDTH;
        for (int x = 0; x < cx; x++) {
            int sx = cx + (((x - cx) * scale) >> 8);
            if (sx < 0) sx = 0;
            dst[x] = rgb565_scale(src[sx], decay);
        }
        /* Top-right: x from W-1 down to cx */
        for (int x = VIZ_DISP_WIDTH - 1; x >= cx; x--) {
            int sx = cx + (((x - cx) * scale) >> 8);
            if (sx >= VIZ_DISP_WIDTH) sx = VIZ_DISP_WIDTH - 1;
            dst[x] = rgb565_scale(src[sx], decay);
        }
    }
    /* Bottom half: y from H-1 down to cy */
    for (int y = VIZ_DISP_HEIGHT - 1; y >= cy; y--) {
        int sy = cy + (((y - cy) * scale) >> 8);
        if (sy >= VIZ_DISP_HEIGHT) sy = VIZ_DISP_HEIGHT - 1;
        uint16_t *dst = fb + y * VIZ_DISP_WIDTH;
        const uint16_t *src = fb + sy * VIZ_DISP_WIDTH;
        for (int x = 0; x < cx; x++) {
            int sx = cx + (((x - cx) * scale) >> 8);
            if (sx < 0) sx = 0;
            dst[x] = rgb565_scale(src[sx], decay);
        }
        for (int x = VIZ_DISP_WIDTH - 1; x >= cx; x--) {
            int sx = cx + (((x - cx) * scale) >> 8);
            if (sx >= VIZ_DISP_WIDTH) sx = VIZ_DISP_WIDTH - 1;
            dst[x] = rgb565_scale(src[sx], decay);
        }
    }
}

/*
 * Zero-RAM in-place camera zoom (50%..200%, 128 = 100% no-op).
 * Zoom-in (>128) traverses outer-to-inner; zoom-out (<128) traverses inner-to-outer
 * so source pixels are always read before being overwritten.
 */
void gfx_camera_zoom(uint16_t *fb, int cx, int cy, uint8_t zoom_param, uint16_t edge_top, uint16_t edge_bot) {
    if (zoom_param >= 126u && zoom_param <= 130u) return;
    int zoom_pct = (zoom_param <= 128u)
        ? (50 + ((int)zoom_param * 50) / 128)
        : (100 + (((int)zoom_param - 128) * 100) / 127);
    if (zoom_pct < 50) zoom_pct = 50;
    int32_t inv_q8 = (256 * 100) / zoom_pct; /* <256 = zoom in, >256 = zoom out */
    if (cx < 0) cx = 0;
    if (cx >= VIZ_DISP_WIDTH) cx = VIZ_DISP_WIDTH - 1;
    if (cy < 0) cy = 0;
    if (cy >= VIZ_DISP_HEIGHT) cy = VIZ_DISP_HEIGHT - 1;

    if (inv_q8 < 256) {
        /* Zoom IN: outer edges inward toward (cx, cy) */
        for (int y = 0; y < cy; y++) {
            int sy = cy + (((y - cy) * inv_q8) >> 8);
            if (sy < 0) sy = 0;
            uint16_t *dst = fb + y * VIZ_DISP_WIDTH;
            const uint16_t *src = fb + sy * VIZ_DISP_WIDTH;
            for (int x = 0; x < cx; x++) {
                int sx = cx + (((x - cx) * inv_q8) >> 8);
                dst[x] = src[sx < 0 ? 0 : sx];
            }
            for (int x = VIZ_DISP_WIDTH - 1; x >= cx; x--) {
                int sx = cx + (((x - cx) * inv_q8) >> 8);
                dst[x] = src[sx >= VIZ_DISP_WIDTH ? VIZ_DISP_WIDTH - 1 : sx];
            }
        }
        for (int y = VIZ_DISP_HEIGHT - 1; y >= cy; y--) {
            int sy = cy + (((y - cy) * inv_q8) >> 8);
            if (sy >= VIZ_DISP_HEIGHT) sy = VIZ_DISP_HEIGHT - 1;
            uint16_t *dst = fb + y * VIZ_DISP_WIDTH;
            const uint16_t *src = fb + sy * VIZ_DISP_WIDTH;
            for (int x = 0; x < cx; x++) {
                int sx = cx + (((x - cx) * inv_q8) >> 8);
                dst[x] = src[sx < 0 ? 0 : sx];
            }
            for (int x = VIZ_DISP_WIDTH - 1; x >= cx; x--) {
                int sx = cx + (((x - cx) * inv_q8) >> 8);
                dst[x] = src[sx >= VIZ_DISP_WIDTH ? VIZ_DISP_WIDTH - 1 : sx];
            }
        }
    } else {
        /* Zoom OUT: inner (cx, cy) outward toward edges, filling margins with backdrop */
        for (int y = cy - 1; y >= 0; y--) {
            int sy = cy + (((y - cy) * inv_q8) >> 8);
            uint16_t *dst = fb + y * VIZ_DISP_WIDTH;
            uint16_t bg = (edge_top == edge_bot) ? edge_top : rgb565_lerp(edge_top, edge_bot, (uint8_t)((y * 255) / (VIZ_DISP_HEIGHT - 1)));
            if ((unsigned)sy >= VIZ_DISP_HEIGHT) {
                for (int x = 0; x < VIZ_DISP_WIDTH; x++) dst[x] = bg;
                continue;
            }
            const uint16_t *src = fb + sy * VIZ_DISP_WIDTH;
            for (int x = cx - 1; x >= 0; x--) {
                int sx = cx + (((x - cx) * inv_q8) >> 8);
                dst[x] = ((unsigned)sx < VIZ_DISP_WIDTH) ? src[sx] : bg;
            }
            for (int x = cx; x < VIZ_DISP_WIDTH; x++) {
                int sx = cx + (((x - cx) * inv_q8) >> 8);
                dst[x] = ((unsigned)sx < VIZ_DISP_WIDTH) ? src[sx] : bg;
            }
        }
        for (int y = cy; y < VIZ_DISP_HEIGHT; y++) {
            int sy = cy + (((y - cy) * inv_q8) >> 8);
            uint16_t *dst = fb + y * VIZ_DISP_WIDTH;
            uint16_t bg = (edge_top == edge_bot) ? edge_top : rgb565_lerp(edge_top, edge_bot, (uint8_t)((y * 255) / (VIZ_DISP_HEIGHT - 1)));
            if ((unsigned)sy >= VIZ_DISP_HEIGHT) {
                for (int x = 0; x < VIZ_DISP_WIDTH; x++) dst[x] = bg;
                continue;
            }
            const uint16_t *src = fb + sy * VIZ_DISP_WIDTH;
            for (int x = cx - 1; x >= 0; x--) {
                int sx = cx + (((x - cx) * inv_q8) >> 8);
                dst[x] = ((unsigned)sx < VIZ_DISP_WIDTH) ? src[sx] : bg;
            }
            for (int x = cx; x < VIZ_DISP_WIDTH; x++) {
                int sx = cx + (((x - cx) * inv_q8) >> 8);
                dst[x] = ((unsigned)sx < VIZ_DISP_WIDTH) ? src[sx] : bg;
            }
        }
    }
}

void gfx_put_pixel_add(uint16_t *fb, int x, int y, uint16_t color) {
    if ((unsigned)x < VIZ_DISP_WIDTH && (unsigned)y < VIZ_DISP_HEIGHT) {
        uint16_t *p = &fb[y * VIZ_DISP_WIDTH + x];
        *p = rgb565_add(*p, color);
    }
}

void gfx_hline(uint16_t *fb, int x0, int x1, int y, uint16_t color) {
    if ((unsigned)y >= VIZ_DISP_HEIGHT) return;
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (x1 < 0 || x0 >= VIZ_DISP_WIDTH) return;
    if (x0 < 0) x0 = 0;
    if (x1 >= VIZ_DISP_WIDTH) x1 = VIZ_DISP_WIDTH - 1;
    uint16_t *row = fb + y * VIZ_DISP_WIDTH;
    for (int x = x0; x <= x1; x++) row[x] = color;
}

void gfx_vline(uint16_t *fb, int x, int y0, int y1, uint16_t color) {
    if ((unsigned)x >= VIZ_DISP_WIDTH) return;
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    if (y1 < 0 || y0 >= VIZ_DISP_HEIGHT) return;
    if (y0 < 0) y0 = 0;
    if (y1 >= VIZ_DISP_HEIGHT) y1 = VIZ_DISP_HEIGHT - 1;
    for (int y = y0; y <= y1; y++) fb[y * VIZ_DISP_WIDTH + x] = color;
}

void gfx_fill_rect(uint16_t *fb, int x, int y, int w, int h, uint16_t color) {
    if (w <= 0 || h <= 0) return;
    int x1 = x + w - 1;
    int y1 = y + h - 1;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x1 >= VIZ_DISP_WIDTH) x1 = VIZ_DISP_WIDTH - 1;
    if (y1 >= VIZ_DISP_HEIGHT) y1 = VIZ_DISP_HEIGHT - 1;
    for (int yy = y; yy <= y1; yy++) {
        uint16_t *row = fb + yy * VIZ_DISP_WIDTH;
        for (int xx = x; xx <= x1; xx++) row[xx] = color;
    }
}

void gfx_draw_rect(uint16_t *fb, int x, int y, int w, int h, uint16_t color) {
    if (w <= 0 || h <= 0) return;
    gfx_hline(fb, x, x + w - 1, y, color);
    gfx_hline(fb, x, x + w - 1, y + h - 1, color);
    gfx_vline(fb, x, y, y + h - 1, color);
    gfx_vline(fb, x + w - 1, y, y + h - 1, color);
}

void gfx_draw_line(uint16_t *fb, int x0, int y0, int x1, int y1, uint16_t color, bool additive) {
    int dx = abs(x1 - x0);
    int sx = (x0 < x1) ? 1 : -1;
    int dy = -abs(y1 - y0);
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        if (additive) gfx_put_pixel_add(fb, x0, y0, color);
        else          gfx_put_pixel(fb, x0, y0, color);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void gfx_draw_circle(uint16_t *fb, int cx, int cy, int r, uint16_t color, bool additive) {
    if (r <= 0) return;
    int x = r, y = 0, err = 1 - x;
    while (x >= y) {
        if (additive) {
            gfx_put_pixel_add(fb, cx + x, cy + y, color);
            gfx_put_pixel_add(fb, cx + y, cy + x, color);
            gfx_put_pixel_add(fb, cx - y, cy + x, color);
            gfx_put_pixel_add(fb, cx - x, cy + y, color);
            gfx_put_pixel_add(fb, cx - x, cy - y, color);
            gfx_put_pixel_add(fb, cx - y, cy - x, color);
            gfx_put_pixel_add(fb, cx + y, cy - x, color);
            gfx_put_pixel_add(fb, cx + x, cy - y, color);
        } else {
            gfx_put_pixel(fb, cx + x, cy + y, color);
            gfx_put_pixel(fb, cx + y, cy + x, color);
            gfx_put_pixel(fb, cx - y, cy + x, color);
            gfx_put_pixel(fb, cx - x, cy + y, color);
            gfx_put_pixel(fb, cx - x, cy - y, color);
            gfx_put_pixel(fb, cx - y, cy - x, color);
            gfx_put_pixel(fb, cx + y, cy - x, color);
            gfx_put_pixel(fb, cx + x, cy - y, color);
        }
        y++;
        if (err < 0) {
            err += 2 * y + 1;
        } else {
            x--;
            err += 2 * (y - x + 1);
        }
    }
}

void gfx_fill_circle(uint16_t *fb, int cx, int cy, int r, uint16_t color) {
    if (r <= 0) return;
    int x = r, y = 0, err = 1 - x;
    while (x >= y) {
        gfx_hline(fb, cx - x, cx + x, cy + y, color);
        gfx_hline(fb, cx - x, cx + x, cy - y, color);
        gfx_hline(fb, cx - y, cx + y, cy + x, color);
        gfx_hline(fb, cx - y, cx + y, cy - x, color);
        y++;
        if (err < 0) {
            err += 2 * y + 1;
        } else {
            x--;
            err += 2 * (y - x + 1);
        }
    }
}

void gfx_draw_diamond(uint16_t *fb, int cx, int cy, int rx, int ry, uint16_t color, bool additive) {
    gfx_draw_line(fb, cx, cy - ry, cx + rx, cy, color, additive);
    gfx_draw_line(fb, cx + rx, cy, cx, cy + ry, color, additive);
    gfx_draw_line(fb, cx, cy + ry, cx - rx, cy, color, additive);
    gfx_draw_line(fb, cx - rx, cy, cx, cy - ry, color, additive);
}

void gfx_draw_arc(uint16_t *fb, int cx, int cy, int r, int thickness,
                  int start_deg, int sweep_deg, uint16_t color) {
    if (sweep_deg <= 0 || r <= 0 || thickness <= 0) return;
    int steps = sweep_deg;
    if (steps > 360) steps = 360;
    for (int i = 0; i <= steps; i++) {
        int deg = start_deg + i;
        while (deg < 0) deg += 360;
        uint16_t a10 = (uint16_t)((deg * 1024) / 360);
        int16_t cs = gfx_cos10(a10);
        int16_t sn = gfx_sin10(a10);
        for (int t = 0; t < thickness; t++) {
            int rr = r - t;
            int px = cx + ((cs * rr) >> 12);
            int py = cy + ((sn * rr) >> 12);
            gfx_put_pixel(fb, px, py, color);
        }
    }
}

/* Minimal 5x7 font covering printable ASCII 32..95 (uppercase + digits + symbols) */
static const uint8_t k_font5x7[64][5] = {
    {0x00,0x00,0x00,0x00,0x00}, /* ' ' */
    {0x00,0x00,0x5F,0x00,0x00}, /* '!' */
    {0x00,0x07,0x00,0x07,0x00}, /* '"' */
    {0x14,0x7F,0x14,0x7F,0x14}, /* '#' */
    {0x24,0x2A,0x7F,0x2A,0x12}, /* '$' */
    {0x23,0x13,0x08,0x64,0x62}, /* '%' */
    {0x36,0x49,0x55,0x22,0x50}, /* '&' */
    {0x00,0x05,0x03,0x00,0x00}, /* ''' */
    {0x00,0x1C,0x22,0x41,0x00}, /* '(' */
    {0x00,0x41,0x22,0x1C,0x00}, /* ')' */
    {0x14,0x08,0x3E,0x08,0x14}, /* '*' */
    {0x08,0x08,0x3E,0x08,0x08}, /* '+' */
    {0x00,0x50,0x30,0x00,0x00}, /* ',' */
    {0x08,0x08,0x08,0x08,0x08}, /* '-' */
    {0x00,0x60,0x60,0x00,0x00}, /* '.' */
    {0x20,0x10,0x08,0x04,0x02}, /* '/' */
    {0x3E,0x51,0x49,0x45,0x3E}, /* '0' */
    {0x00,0x42,0x7F,0x40,0x00}, /* '1' */
    {0x42,0x61,0x51,0x49,0x46}, /* '2' */
    {0x21,0x41,0x45,0x4B,0x31}, /* '3' */
    {0x18,0x14,0x12,0x7F,0x10}, /* '4' */
    {0x27,0x45,0x45,0x45,0x39}, /* '5' */
    {0x3C,0x4A,0x49,0x49,0x30}, /* '6' */
    {0x01,0x71,0x09,0x05,0x03}, /* '7' */
    {0x36,0x49,0x49,0x49,0x36}, /* '8' */
    {0x06,0x49,0x49,0x29,0x1E}, /* '9' */
    {0x00,0x36,0x36,0x00,0x00}, /* ':' */
    {0x00,0x56,0x36,0x00,0x00}, /* ';' */
    {0x08,0x14,0x22,0x41,0x00}, /* '<' */
    {0x14,0x14,0x14,0x14,0x14}, /* '=' */
    {0x00,0x41,0x22,0x14,0x08}, /* '>' */
    {0x02,0x01,0x51,0x09,0x06}, /* '?' */
    {0x32,0x49,0x79,0x41,0x3E}, /* '@' */
    {0x7E,0x11,0x11,0x11,0x7E}, /* 'A' */
    {0x7F,0x49,0x49,0x49,0x36}, /* 'B' */
    {0x3E,0x41,0x41,0x41,0x22}, /* 'C' */
    {0x7F,0x41,0x41,0x22,0x1C}, /* 'D' */
    {0x7F,0x49,0x49,0x49,0x41}, /* 'E' */
    {0x7F,0x09,0x09,0x09,0x01}, /* 'F' */
    {0x3E,0x41,0x49,0x49,0x7A}, /* 'G' */
    {0x7F,0x08,0x08,0x08,0x7F}, /* 'H' */
    {0x00,0x41,0x7F,0x41,0x00}, /* 'I' */
    {0x20,0x40,0x41,0x3F,0x01}, /* 'J' */
    {0x7F,0x08,0x14,0x22,0x41}, /* 'K' */
    {0x7F,0x40,0x40,0x40,0x40}, /* 'L' */
    {0x7F,0x02,0x0C,0x02,0x7F}, /* 'M' */
    {0x7F,0x04,0x08,0x10,0x7F}, /* 'N' */
    {0x3E,0x41,0x41,0x41,0x3E}, /* 'O' */
    {0x7F,0x09,0x09,0x09,0x06}, /* 'P' */
    {0x3E,0x41,0x51,0x21,0x5E}, /* 'Q' */
    {0x7F,0x09,0x19,0x29,0x46}, /* 'R' */
    {0x46,0x49,0x49,0x49,0x31}, /* 'S' */
    {0x01,0x01,0x7F,0x01,0x01}, /* 'T' */
    {0x3F,0x40,0x40,0x40,0x3F}, /* 'U' */
    {0x1F,0x20,0x40,0x20,0x1F}, /* 'V' */
    {0x3F,0x40,0x38,0x40,0x3F}, /* 'W' */
    {0x63,0x14,0x08,0x14,0x63}, /* 'X' */
    {0x07,0x08,0x70,0x08,0x07}, /* 'Y' */
    {0x61,0x51,0x49,0x45,0x43}, /* 'Z' */
    {0x00,0x7F,0x41,0x41,0x00}, /* '[' */
    {0x02,0x04,0x08,0x10,0x20}, /* '\' */
    {0x00,0x41,0x41,0x7F,0x00}, /* ']' */
    {0x04,0x02,0x01,0x02,0x04}, /* '^' */
    {0x40,0x40,0x40,0x40,0x40}  /* '_' */
};

void gfx_draw_char(uint16_t *fb, int x, int y, char c, uint16_t color, uint8_t scale) {
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    if (c < 32 || c > 95) c = '?';
    if (scale == 0) scale = 1;
    const uint8_t *cols = k_font5x7[c - 32];
    for (int col = 0; col < 5; col++) {
        uint8_t bits = cols[col];
        for (int row = 0; row < 7; row++) {
            if (bits & (1u << row)) {
                if (scale == 1) {
                    gfx_put_pixel(fb, x + col, y + row, color);
                } else {
                    gfx_fill_rect(fb, x + col * scale, y + row * scale, scale, scale, color);
                }
            }
        }
    }
}

void gfx_draw_text(uint16_t *fb, int x, int y, const char *str, uint16_t color, uint8_t scale) {
    if (!str) return;
    if (scale == 0) scale = 1;
    int cx = x;
    while (*str) {
        if (*str == '\n') {
            cx = x;
            y += 9 * scale;
        } else {
            gfx_draw_char(fb, cx, y, *str, color, scale);
            cx += 6 * scale;
        }
        str++;
    }
}
