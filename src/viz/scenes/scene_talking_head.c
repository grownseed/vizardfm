#include "scene_common.h"
#include <string.h>

/* ============================================================================
 * Scene 7: Talking Head (Composable 5-Layer Bold Broadcast Scene)
 * Pure integer C11 for 240x240 RGB565 FM-1 TFT — mirrors bbs/src/scenes/talking_head.js
 * Controls:
 *   K1: Host      (0=None, 1=News Anchor, 2=Charlie, 3=Monster, 4=Robot,
 *                  5=Clown, 6=Frog, 7=Giant Baby, 8=Ghost)
 *   K2: Desk      (0=None, 1=News Desk, 2=DJ Booth, 3=Synth Console, 4=Podium,
 *                  5=Bar Counter, 6=Arcade Cabinet, 7=Control Panel, 8=Cauldron Altar)
 *   K3: Ad Screen (0=None, 1=BUY NOW!, 2=Breaking News, 3=OBEY, 4=Free Pizza,
 *                  5=Call 555, 6=Test Pattern, 7=Soda Pop, 8=Vote Yes)
 *   K4: Backdrop  (0=None, 1=Velvet Curtain, 2=Fire, 3=Crowd, 4=City Skyline,
 *                  5=Sunburst Rays, 6=Starfield, 7=Brick Wall, 8=Audio Wall)
 *   K5: Atmo      (0=None, 1=Smoke, 2=Wind & Leaves, 3=Rain, 4=Confetti,
 *                  5=CRT Glitch, 6=Spotlights, 7=Snow, 8=Camera Flashes)
 *   K6: Speed     (25%..200%)
 *   K7: Opacity   (0%..100% Atmosphere intensity)
 *   K8: Zoom      (50%..200%, 128=100%)
 * Display order (back -> front): Backdrop -> Host -> Desk -> Ad Screen -> Atmosphere
 * ============================================================================ */

#define TH_MAX_FLASHES 5

typedef struct {
    int16_t x;
    int16_t y;
    uint8_t life;
} th_flash_t;

static uint32_t   g_th_ticks = 0;   /* Q8 scaled frame ticks */
static uint8_t    g_th_voice = 0;
static uint8_t    g_th_bass  = 0;
static uint8_t    g_th_high  = 0;
static th_flash_t g_th_flashes[TH_MAX_FLASHES];

static inline uint32_t th_hash(uint32_t n) {
    n = (n ^ 61u) ^ (n >> 16);
    n += (n << 3);
    n ^= (n >> 4);
    n *= 0x27D4EB2Du;
    return n ^ (n >> 15);
}

static inline int th_wrap(int v, int m) {
    int r = v % m;
    return (r < 0) ? (r + m) : r;
}

static inline int th_clamp(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static uint8_t th_band_avg(const viz_frame_t *f, const viz_scene_ctx_t *ctx, int lo, int hi) {
    uint32_t sum = 0;
    for (int i = lo; i <= hi; i++) sum += apply_gain(f->bands[i], ctx->master_gain);
    return (uint8_t)(sum / (uint32_t)(hi - lo + 1));
}

static void th_hline_add(uint16_t *fb, int x0, int x1, int y, uint16_t col) {
    if (y < 0 || y >= VIZ_DISP_HEIGHT || col == 0u) return;
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (x1 < 0 || x0 >= VIZ_DISP_WIDTH) return;
    if (x0 < 0) x0 = 0;
    if (x1 >= VIZ_DISP_WIDTH) x1 = VIZ_DISP_WIDTH - 1;
    uint16_t *row = fb + y * VIZ_DISP_WIDTH;
    for (int x = x0; x <= x1; x++) row[x] = rgb565_add(row[x], col);
}

static void th_vline_add(uint16_t *fb, int x, int y0, int y1, uint16_t col) {
    if (x < 0 || x >= VIZ_DISP_WIDTH || col == 0u) return;
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    if (y1 < 0 || y0 >= VIZ_DISP_HEIGHT) return;
    if (y0 < 0) y0 = 0;
    if (y1 >= VIZ_DISP_HEIGHT) y1 = VIZ_DISP_HEIGHT - 1;
    for (int y = y0; y <= y1; y++) {
        uint16_t *p = &fb[y * VIZ_DISP_WIDTH + x];
        *p = rgb565_add(*p, col);
    }
}

static void th_blend_hline(uint16_t *fb, int x0, int x1, int y, uint16_t col, uint8_t alpha) {
    if (y < 0 || y >= VIZ_DISP_HEIGHT || alpha == 0u) return;
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (x1 < 0 || x0 >= VIZ_DISP_WIDTH) return;
    if (x0 < 0) x0 = 0;
    if (x1 >= VIZ_DISP_WIDTH) x1 = VIZ_DISP_WIDTH - 1;
    uint16_t *row = fb + y * VIZ_DISP_WIDTH;
    if (alpha >= 250u) {
        for (int x = x0; x <= x1; x++) row[x] = col;
    } else {
        for (int x = x0; x <= x1; x++) row[x] = rgb565_lerp(row[x], col, alpha);
    }
}

static void th_blend_rect(uint16_t *fb, int x, int y, int w, int h, uint16_t col, uint8_t alpha) {
    if (w <= 0 || h <= 0 || alpha == 0u) return;
    for (int r = 0; r < h; r++) {
        th_blend_hline(fb, x, x + w - 1, y + r, col, alpha);
    }
}

static void th_fill_ellipse(uint16_t *fb, int cx, int cy, int rx, int ry, uint16_t col) {
    if (rx <= 0 || ry <= 0) return;
    int32_t rx2 = (int32_t)rx * rx;
    int32_t ry2 = (int32_t)ry * ry;
    for (int dy = -ry; dy <= ry; dy++) {
        int y = cy + dy;
        if (y < 0 || y >= VIZ_DISP_HEIGHT) continue;
        /* Integer sqrt of rx^2 * (1 - dy^2/ry^2) */
        int32_t num = rx2 * (ry2 - (int32_t)dy * dy);
        if (num <= 0) {
            gfx_put_pixel(fb, cx, y, col);
            continue;
        }
        int32_t v = num / ry2;
        int dx = 0;
        while ((dx + 1) * (dx + 1) <= v) dx++;
        gfx_hline(fb, cx - dx, cx + dx, y, col);
    }
}

static void th_blend_circle(uint16_t *fb, int cx, int cy, int r, uint16_t col, uint8_t alpha) {
    if (r <= 0 || alpha == 0u) return;
    int32_t r2 = (int32_t)r * r;
    for (int dy = -r; dy <= r; dy++) {
        int y = cy + dy;
        if (y < 0 || y >= VIZ_DISP_HEIGHT) continue;
        int dx = 0;
        int32_t rem = r2 - (int32_t)dy * dy;
        while ((dx + 1) * (dx + 1) <= rem) dx++;
        th_blend_hline(fb, cx - dx, cx + dx, y, col, alpha);
    }
}

static void th_fill_tri(uint16_t *fb, int x0, int y0, int x1, int y1, int x2, int y2, uint16_t col) {
    if (y0 > y1) { int tx = x0, ty = y0; x0 = x1; y0 = y1; x1 = tx; y1 = ty; }
    if (y1 > y2) { int tx = x1, ty = y1; x1 = x2; y1 = y2; x2 = tx; y2 = ty; }
    if (y0 > y1) { int tx = x0, ty = y0; x0 = x1; y0 = y1; x1 = tx; y1 = ty; }
    int total_h = y2 - y0;
    if (total_h <= 0) return;
    for (int y = y0; y <= y2; y++) {
        if (y < 0 || y >= VIZ_DISP_HEIGHT) continue;
        bool upper = (y < y1) || (y1 == y2);
        int seg_h = upper ? (y1 - y0) : (y2 - y1);
        if (seg_h <= 0) seg_h = 1;
        int xa = x0 + ((x2 - x0) * (y - y0)) / total_h;
        int xb = upper ? (x0 + ((x1 - x0) * (y - y0)) / seg_h)
                       : (x1 + ((x2 - x1) * (y - y1)) / seg_h);
        gfx_hline(fb, xa, xb, y, col);
    }
}

/* Compact 3x5 chunky pixel bitmap font for large-pixel Ad Screens */
static void th_glyph3x5(char ch, uint8_t out[5]) {
    static const struct { char c; uint8_t r[5]; } k_tbl[] = {
        { 'A', {2,5,7,5,5} }, { 'B', {6,5,6,5,6} }, { 'C', {3,4,4,4,3} }, { 'D', {6,5,5,5,6} },
        { 'E', {7,4,6,4,7} }, { 'F', {7,4,6,4,4} }, { 'G', {3,4,5,5,3} }, { 'H', {5,5,7,5,5} },
        { 'I', {7,2,2,2,7} }, { 'K', {5,5,6,5,5} }, { 'L', {4,4,4,4,7} }, { 'M', {5,7,7,5,5} },
        { 'N', {6,5,5,5,5} }, { 'O', {2,5,5,5,2} }, { 'P', {6,5,6,4,4} }, { 'R', {6,5,6,5,5} },
        { 'S', {3,4,2,1,6} }, { 'T', {7,2,2,2,2} }, { 'U', {5,5,5,5,7} }, { 'V', {5,5,5,5,2} },
        { 'W', {5,5,7,7,5} }, { 'Y', {5,5,2,2,2} }, { 'Z', {7,1,2,4,7} }, { '0', {7,5,5,5,7} },
        { '1', {2,6,2,2,7} }, { '5', {7,4,7,1,7} }, { '9', {7,5,7,1,7} }, { '!', {2,2,2,0,2} },
        { '$', {2,7,6,3,2} }, { '-', {0,0,7,0,0} }, { '*', {0,5,2,5,0} },
    };
    memset(out, 0, 5);
    for (size_t i = 0; i < sizeof(k_tbl) / sizeof(k_tbl[0]); i++) {
        if (k_tbl[i].c == ch) {
            memcpy(out, k_tbl[i].r, 5);
            return;
        }
    }
}

static void th_draw_px_text(uint16_t *fb, const char *s, int gx, int gy, int cell,
                            int ox, int oy, uint16_t col, int clip_w) {
    for (int i = 0; s[i] != '\0'; i++) {
        uint8_t rows[5];
        th_glyph3x5(s[i], rows);
        int cx = gx + i * 4;
        for (int r = 0; r < 5; r++) {
            for (int c = 0; c < 3; c++) {
                if (rows[r] & (4u >> c)) {
                    int px = cx + c;
                    if (px >= 0 && px < clip_w) {
                        gfx_fill_rect(fb, ox + px * cell, oy + (gy + r) * cell, cell - 1, cell - 1, col);
                    }
                }
            }
        }
    }
}

static void th_draw_px_sprite(uint16_t *fb, const char *const *rows, int nrows, int gx, int gy,
                              int cell, int ox, int oy, uint16_t col) {
    for (int r = 0; r < nrows; r++) {
        for (int c = 0; rows[r][c] != '\0'; c++) {
            if (rows[r][c] == '#') {
                gfx_fill_rect(fb, ox + (gx + c) * cell, oy + (gy + r) * cell, cell - 1, cell - 1, col);
            }
        }
    }
}

static void scene_talking_head_init(void) {
    g_th_ticks = 0;
    g_th_voice = 0;
    g_th_bass  = 0;
    g_th_high  = 0;
    memset(g_th_flashes, 0, sizeof(g_th_flashes));
}

static void th_draw_bg_grad(uint16_t *fb, uint16_t top, uint16_t mid, uint16_t bot) {
    if (top == mid && mid == bot) {
        gfx_clear(fb, top);
        return;
    }
    const int split_y = 115;
    for (int y = 0; y < VIZ_DISP_HEIGHT; y++) {
        uint16_t rc;
        if (y <= split_y) {
            uint8_t t = (uint8_t)((y * 255) / split_y);
            rc = rgb565_lerp(top, mid, t);
        } else {
            uint8_t t = (uint8_t)(((y - split_y) * 255) / (VIZ_DISP_HEIGHT - 1 - split_y));
            rc = rgb565_lerp(mid, bot, t);
        }
        gfx_hline(fb, 0, VIZ_DISP_WIDTH - 1, y, rc);
    }
}

/* ============================================================================
 * LAYER 1 (Back): BACKDROP (K4: 1..8)
 * ============================================================================ */
static void th_draw_backdrop(uint16_t *fb, uint8_t opt, uint32_t tk, const viz_frame_t *f,
                             const viz_scene_ctx_t *ctx, const viz_world_colors_t *wc) {
    uint16_t c  = wc->c_far;
    uint16_t c2 = wc->c_mid;
    uint16_t dim = rgb565_lerp(wc->bd_top, c, 96);

    if (opt == 1u) { /* Velvet Curtain */
        for (int i = 0; i < 10; i++) {
            int sway = (gfx_sin8((uint8_t)(tk * 2u + (uint32_t)(i * 22))) * (2 + (g_th_bass >> 5))) >> 7;
            int x0 = i * 24 + sway;
            if (i & 1) gfx_fill_rect(fb, x0, 0, 24, 200, dim);
            gfx_draw_line(fb, x0, 0, x0 + sway, 200, c, false);
        }
        gfx_fill_rect(fb, 0, 0, 240, 14, c);
    } else if (opt == 2u) { /* Fire */
        for (int i = 0; i < 10; i++) {
            int x = i * 24 + 12;
            uint8_t b = apply_gain(f->bands[i], ctx->master_gain);
            int fh = 72 + ((gfx_sin8((uint8_t)(tk * 5u + (uint32_t)(i * 29))) * 22) >> 7) + (b >> 2);
            th_fill_tri(fb, x - 18, 220, x, 220 - fh, x + 18, 220, dim);
            th_fill_tri(fb, x - 10, 220, x, 220 - (fh * 2) / 3, x + 10, 220, c2);
        }
    } else if (opt == 3u) { /* Crowd */
        for (int r = 0; r < 2; r++) {
            int n = 10 + r * 2;
            int base_y = 148 + r * 26;
            int rad = 10 + r * 2;
            uint16_t col = (r == 0) ? dim : c;
            for (int i = 0; i < n; i++) {
                int x = (i * 240) / n + (120 / n);
                int hop = (gfx_sin8((uint8_t)(tk * 6u + (uint32_t)(i * 31 + r * 40))) * (6 + (g_th_bass >> 4))) >> 7;
                if (hop < 0) hop = -hop;
                int hy = base_y - hop;
                gfx_fill_circle(fb, x, hy, rad, col);
                gfx_fill_rect(fb, x - rad - 3, hy + rad, (rad + 3) * 2, 24, col);
                if (((i + r) % 3) == 0) {
                    int wv = (gfx_sin8((uint8_t)(tk * 8u + (uint32_t)(i * 27))) * 8) >> 7;
                    gfx_draw_line(fb, x + rad, hy + 4, x + rad + 6 + wv, hy - 16 - hop, c2, false);
                }
            }
        }
    } else if (opt == 4u) { /* City Skyline */
        gfx_fill_circle(fb, 40, 44, 16, c);
        for (int i = 0; i < 12; i++) {
            int bh = 54 + (int)(th_hash((uint32_t)(i * 19 + 3)) % 92u);
            int bx = i * 20;
            int by = 196 - bh;
            gfx_fill_rect(fb, bx + 1, by, 18, bh + 30, wc->bd_top);
            gfx_draw_rect(fb, bx + 1, by, 18, bh + 30, c);
            for (int wy = by + 6; wy < 190; wy += 12) {
                for (int wx = 0; wx < 2; wx++) {
                    uint32_t h = th_hash((uint32_t)(i * 37 + wy * 7 + wx));
                    if ((h & 3u) != 0u && (((tk >> 4) + h) % 7u != 0u || f->beat_pulse > 160u)) {
                        gfx_fill_rect(fb, bx + 4 + wx * 7, wy, 4, 5, c2);
                    }
                }
            }
        }
    } else if (opt == 5u) { /* Sunburst Rays */
        int cx = 116, cy = 110;
        uint16_t rot = (uint16_t)((tk * 3u) & 1023u);
        for (int i = 0; i < 12; i++) {
            uint16_t a0 = (uint16_t)((rot + (uint32_t)i * 85u) & 1023u);
            uint16_t a1 = (uint16_t)((a0 + 36u) & 1023u);
            int x1 = cx + ((gfx_cos10(a0) * 190) >> 12);
            int y1 = cy + ((gfx_sin10(a0) * 190) >> 12);
            int x2 = cx + ((gfx_cos10(a1) * 190) >> 12);
            int y2 = cy + ((gfx_sin10(a1) * 190) >> 12);
            th_fill_tri(fb, cx, cy, x1, y1, x2, y2, dim);
        }
    } else if (opt == 6u) { /* Starfield */
        for (int i = 0; i < 36; i++) {
            uint32_t h = th_hash((uint32_t)(i * 23 + 11));
            int spd = 1 + (int)(h % 3u);
            int sx = th_wrap((int)(h % 240u) - (int)(tk * (uint32_t)spd), 240);
            int sy = (int)((h >> 8) % 184u);
            int sz = 2 + (int)((h >> 16) % 3u);
            uint16_t col = (i & 1) ? c : c2;
            gfx_fill_rect(fb, sx, sy, sz, sz, col);
            if (i < 4) gfx_draw_line(fb, sx, sy, sx + 18, sy - 4, c2, true);
        }
    } else if (opt == 7u) { /* Brick Wall with audio-reactive randomly illuminated bricks */
        uint32_t step_t = tk >> 3;
        for (int row = 0; row < 12; row++) {
            int y = row * 17;
            int off = (row & 1) ? 18 : 0;
            for (int col = -1; col < 8; col++) {
                int x = col * 36 + off;
                uint32_t h = th_hash((uint32_t)(row * 37 + col * 19 + 5));
                uint8_t b = apply_gain(f->bands[h & 15u], ctx->master_gain);
                uint32_t gate = th_hash(step_t * 17u + h) & 255u;
                if (b > 60u && gate < ((uint32_t)b + (uint32_t)(f->beat_pulse >> 1))) {
                    uint16_t bcol = ((row + col) & 1) ? wc->c_viz : c2;
                    uint8_t ba = (uint8_t)th_clamp(48 + ((int)b * 150) / 255, 0, 210);
                    th_blend_rect(fb, x + 2, y + 2, 32, 13, bcol, ba);
                }
            }
        }
        for (int row = 0; row < 12; row++) {
            int y = row * 17;
            gfx_hline(fb, 0, 239, y, dim);
            int off = (row & 1) ? 18 : 0;
            for (int x = off; x < 240; x += 36) gfx_vline(fb, x, y, y + 16, dim);
        }
        th_blend_circle(fb, 116, 102, 62 + (g_th_bass >> 4), c2, 48);
    } else if (opt == 8u) { /* Audio Wall */
        for (int i = 0; i < 16; i++) {
            uint8_t b = apply_gain(f->bands[i], ctx->master_gain);
            int segs = 1 + ((int)b * 10) / 255;
            for (int s = 0; s < segs; s++) {
                uint16_t col = (s >= 7) ? c2 : c;
                gfx_fill_rect(fb, i * 15 + 2, 184 - (s + 1) * 14, 11, 10, col);
            }
        }
    }
}

static void th_fill_top_semicircle(uint16_t *fb, int cx, int cy, int r,
                                   uint16_t fill_col, uint16_t out_col) {
    if (r <= 0) return;
    int r2 = r * r;
    int ir2 = (r > 2) ? (r - 2) * (r - 2) : 0;
    for (int dy = -r; dy <= 0; dy++) {
        int y = cy + dy;
        if (y < 0 || y >= VIZ_DISP_HEIGHT) continue;
        int dx = 0;
        while ((dx + 1) * (dx + 1) + dy * dy <= r2) dx++;
        gfx_hline(fb, cx - dx, cx + dx, y, fill_col);
        for (int x = -dx; x <= dx; x++) {
            if (x * x + dy * dy >= ir2) {
                int px = cx + x;
                if (px >= 0 && px < VIZ_DISP_WIDTH) fb[y * VIZ_DISP_WIDTH + px] = out_col;
            }
        }
    }
}

/* ============================================================================
 * LAYER 2: HOST (K1: 1..8) — Broad unmistakable audio-reactive silhouettes
 * ============================================================================ */
static void th_draw_host(uint16_t *fb, uint8_t opt, uint32_t tk, const viz_frame_t *f,
                         const viz_scene_ctx_t *ctx, const viz_world_colors_t *wc) {
    int bob = ((gfx_sin8((uint8_t)(tk * 3u)) * 3) >> 7) - (g_th_bass >> 5);
    int cx = 116;
    int cy = 104 + bob;
    int r  = 44;
    uint16_t cMain = wc->c_main;
    uint16_t cAcc  = wc->c_viz;
    uint16_t cDark = wc->bd_top;
    int voice = (int)g_th_voice;
    int bass  = (int)g_th_bass;

    /* Shared broad torso silhouette (skipped for Ghost) */
    if (opt != 8u) {
        int sw = (opt == 7u) ? 46 : ((opt == 3u) ? 78 : 68);
        th_fill_ellipse(fb, cx, cy + 72, sw, 42, cMain);
        gfx_fill_rect(fb, cx - sw, cy + 72, sw * 2, 60, cMain);
    }

    if (opt == 1u) { /* 1. News Anchor */
        /* Suit V-neck & tie */
        th_fill_tri(fb, cx - 18, cy + 40, cx + 18, cy + 40, cx, cy + 84, cDark);
        th_fill_tri(fb, cx - 7, cy + 44, cx + 7, cy + 44, cx, cy + 84, cAcc);
        /* Broad square-jaw head (top sits cleanly under the hair cap) */
        gfx_fill_rect(fb, cx - 36, cy - 30, 72, 72, cMain);
        /* Sculpted swooped anchor hair cap (cleanly above forehead, no stray circle) */
        for (int u = -40; u <= 40; u++) {
            int rem = 1600 - u * u;
            int dy = 0;
            while ((dy + 1) * (dy + 1) * 1600 <= rem * 1024) dy++;
            int swoop = (u > 0) ? (u * (40 - u)) / 140 : 0;
            int top_y = cy - 18 - dy - swoop;
            int bot_y = cy - 30 + (u * u * 12) / 1600;
            if (bot_y > cy - 18) bot_y = cy - 18;
            if (top_y <= bot_y) {
                int px = cx + u;
                gfx_vline(fb, px, top_y, bot_y, cDark);
                gfx_vline(fb, px, top_y, top_y + 1, cMain);
                if (u <= -39 || u >= 39) gfx_vline(fb, px, top_y, bot_y, cMain);
            }
        }
        /* Thick reactive brows + eyes */
        int blift = (voice * 7) >> 8;
        gfx_fill_rect(fb, cx - 26, cy - 16 - blift, 18, 6, cDark);
        gfx_fill_rect(fb, cx + 8,  cy - 16 - blift, 18, 6, cDark);
        gfx_fill_circle(fb, cx - 16, cy - 4, 5, cDark);
        gfx_fill_circle(fb, cx + 16, cy - 4, 5, cDark);
        /* Big talking mouth */
        int mh = 5 + ((voice * 24) >> 8);
        gfx_fill_rect(fb, cx - 18, cy + 12, 36, mh, cDark);
        if (mh > 11) gfx_fill_rect(fb, cx - 14, cy + 14, 28, 4, cMain);
    } else if (opt == 2u) { /* 2. Charlie */
        /* Bow-tie */
        th_fill_tri(fb, cx, cy + 46, cx - 18, cy + 36, cx - 18, cy + 56, cDark);
        th_fill_tri(fb, cx, cy + 46, cx + 18, cy + 36, cx + 18, cy + 56, cDark);
        /* Round-oval head */
        th_fill_ellipse(fb, cx, cy, 36, 42, cMain);
        /* Bouncing bowler hat (top half dome + brim, matching BBS) */
        int hpop = (bass * 15) >> 8;
        int hy = cy - 32 - hpop;
        th_fill_top_semicircle(fb, cx, hy, 30, cDark, cMain);
        gfx_fill_rect(fb, cx - 46, hy - 3, 92, 7, cMain);
        /* Big round eyes */
        gfx_fill_circle(fb, cx - 14, cy - 8, 6, cDark);
        gfx_fill_circle(fb, cx + 14, cy - 8, 6, cDark);
        /* Iconic square toothbrush mustache twitching */
        int sy = cy + 6 - ((voice * 6) >> 8);
        gfx_fill_rect(fb, cx - 10, sy, 20, 9, cDark);
        /* Mouth below mustache */
        int mh = 3 + ((voice * 16) >> 8);
        th_fill_ellipse(fb, cx, cy + 23, 13, mh, cDark);
    } else if (opt == 3u) { /* 3. Monster */
        /* Twin curved horns */
        int hlift = (bass * 8) >> 8;
        th_fill_tri(fb, cx - 34, cy - 36, cx - 58, cy - 72 - hlift, cx - 16, cy - 42, cAcc);
        th_fill_tri(fb, cx + 34, cy - 36, cx + 58, cy - 72 - hlift, cx + 16, cy - 42, cAcc);
        /* Broad blocky skull */
        gfx_fill_rect(fb, cx - 44, cy - 40, 88, 84, cMain);
        /* Slanted angry eyes */
        th_fill_tri(fb, cx - 32, cy - 22, cx - 8, cy - 10, cx - 28, cy - 4, cDark);
        th_fill_tri(fb, cx + 32, cy - 22, cx + 8, cy - 10, cx + 28, cy - 4, cDark);
        /* Huge toothy chomping jaw */
        int jaw = 8 + ((voice * 28) >> 8);
        int my = cy + 6;
        gfx_fill_rect(fb, cx - 34, my, 68, jaw, cDark);
        int th = th_clamp(jaw / 2, 3, 11);
        for (int i = 0; i < 4; i++) {
            int tx = cx - 28 + i * 18;
            th_fill_tri(fb, tx, my, tx + 5, my + th, tx + 10, my, cMain);
            th_fill_tri(fb, tx + 3, my + jaw, tx + 8, my + jaw - th, tx + 13, my + jaw, cMain);
        }
    } else if (opt == 4u) { /* 4. Robot */
        int ab = (bass * 10) >> 8;
        gfx_draw_line(fb, cx - 22, cy - 38, cx - 32, cy - 62 - ab, cMain, false);
        gfx_draw_line(fb, cx + 22, cy - 38, cx + 32, cy - 62 - ab, cMain, false);
        int ar = 6 + (f->beat_pulse >> 6);
        gfx_fill_circle(fb, cx - 32, cy - 64 - ab, ar, cAcc);
        gfx_fill_circle(fb, cx + 32, cy - 64 - ab, ar, cAcc);
        /* Boxy head + ear bolts */
        gfx_fill_rect(fb, cx - 50, cy - 10, 100, 20, cMain);
        gfx_fill_rect(fb, cx - 42, cy - 38, 84, 78, cMain);
        /* Square LED eyes */
        gfx_fill_rect(fb, cx - 28, cy - 20, 20, 18, cDark);
        gfx_fill_rect(fb, cx + 8,  cy - 20, 20, 18, cDark);
        int es = 10 + (bass >> 5);
        gfx_fill_rect(fb, cx - 18 - es / 2, cy - 11 - es / 2, es, es, cAcc);
        gfx_fill_rect(fb, cx + 18 - es / 2, cy - 11 - es / 2, es, es, cAcc);
        /* LED equalizer bar mouth */
        gfx_fill_rect(fb, cx - 32, cy + 6, 64, 24, cDark);
        for (int i = 0; i < 7; i++) {
            uint8_t b = apply_gain(f->bands[2 + i * 2], ctx->master_gain);
            int bh = 3 + ((((int)b + (voice >> 1)) * 18) >> 8);
            if (bh > 20) bh = 20;
            gfx_fill_rect(fb, cx - 28 + i * 8, cy + 18 - bh / 2, 6, bh, cAcc);
        }
    } else if (opt == 5u) { /* 5. Clown */
        /* Ruffled collar */
        for (int i = 0; i < 6; i++) {
            int px = cx - 45 + i * 18;
            th_fill_tri(fb, px, cy + 38, px + 9, cy + 56, px + 18, cy + 38, cAcc);
        }
        /* Giant puffy side-hair tufts */
        int puff = 18 + (bass >> 5);
        gfx_fill_circle(fb, cx - 42, cy - 18, puff, cAcc);
        gfx_fill_circle(fb, cx + 42, cy - 18, puff, cAcc);
        gfx_fill_circle(fb, cx - 44, cy + 2,  puff - 3, cAcc);
        gfx_fill_circle(fb, cx + 44, cy + 2,  puff - 3, cAcc);
        /* Round face */
        gfx_fill_circle(fb, cx, cy, 39, cMain);
        gfx_fill_circle(fb, cx - 15, cy - 15, 6, cDark);
        gfx_fill_circle(fb, cx + 15, cy - 15, 6, cDark);
        /* Wide exaggerated mouth cleanly BELOW nose (anchored at cy + 15, expands downward) */
        int mh = 5 + ((voice * 16) >> 8);
        int mry = mh / 2;
        if (mry < 3) mry = 3;
        th_fill_ellipse(fb, cx, cy + 15 + mry, 22, mry, cDark);
        gfx_fill_rect(fb, cx - 22, cy + 15, 44, mry, cDark);
        /* Giant honking pulsing nose (cleanly above mouth, drawn last) */
        int nr = 9 + (bass >> 6);
        gfx_fill_circle(fb, cx, cy - 2, nr, cAcc);
        gfx_draw_circle(fb, cx, cy - 2, nr, cDark, false);
    } else if (opt == 6u) { /* 6. Frog */
        /* Inflating throat sac */
        int sr = 20 + ((bass + voice) >> 4);
        th_fill_ellipse(fb, cx, cy + 36, sr + 4, (sr * 3) / 4, cAcc);
        /* Wide flat head */
        th_fill_ellipse(fb, cx, cy + 2, 52, 31, cMain);
        /* Giant bulging top-mounted eyes */
        int ey = cy - 27 - (bass >> 6);
        for (int s = -1; s <= 1; s += 2) {
            int ex = cx + s * 27;
            gfx_fill_circle(fb, ex, ey, 19, cMain);
            gfx_fill_circle(fb, ex, ey, 10, cDark);
            gfx_fill_circle(fb, ex + s * 3, ey - 2, 3, cAcc);
        }
        /* Super-wide croaking mouth */
        int mh = 4 + ((voice * 23) >> 8);
        th_fill_ellipse(fb, cx, cy + 11, 40, mh, cDark);
    } else if (opt == 7u) { /* 7. Giant Baby */
        int br = 54;
        /* Single top curl */
        gfx_draw_circle(fb, cx, cy - br - 6 - (bass >> 6), 11, cMain, false);
        gfx_draw_circle(fb, cx, cy - br - 6 - (bass >> 6), 10, cMain, false);
        /* Big ears + massive round head */
        gfx_fill_circle(fb, cx - br + 2, cy, 12, cMain);
        gfx_fill_circle(fb, cx + br - 2, cy, 12, cMain);
        gfx_fill_circle(fb, cx, cy, br, cMain);
        /* Big glowing cheeks */
        th_blend_circle(fb, cx - 29, cy + 9, 12, cAcc, 140);
        th_blend_circle(fb, cx + 29, cy + 9, 12, cAcc, 140);
        /* Huge round eyes + highlights */
        gfx_fill_circle(fb, cx - 19, cy - 10, 9, cDark);
        gfx_fill_circle(fb, cx + 19, cy - 10, 9, cDark);
        gfx_fill_circle(fb, cx - 22, cy - 13, 3, cMain);
        gfx_fill_circle(fb, cx + 16, cy - 13, 3, cMain);
        /* Wide crying/giggling mouth */
        int mw = 15 + ((voice * 9) >> 8);
        int mh = 6 + ((voice * 23) >> 8);
        th_fill_ellipse(fb, cx, cy + 19, mw, mh, cDark);
    } else if (opt == 8u) { /* 8. Ghost */
        int gy = cy + ((gfx_sin8((uint8_t)(tk * 2u)) * 10) >> 7);
        gfx_fill_circle(fb, cx, gy - 10, r + 2, cMain);
        gfx_fill_rect(fb, cx - r - 2, gy - 10, (r + 2) * 2, 86, cMain);
        /* Undulating wavy hem scallops */
        for (int i = 0; i < 4; i++) {
            int sx = cx - 34 + i * 22;
            int wy = gy + 74 + ((gfx_sin8((uint8_t)(tk * 6u + (uint32_t)(i * 48))) * 8) >> 7);
            gfx_fill_circle(fb, sx, wy, 12, cMain);
        }
        /* Big hollow oval eyes */
        th_fill_ellipse(fb, cx - 16, gy - 12, 8, 12 + (bass >> 6), cDark);
        th_fill_ellipse(fb, cx + 16, gy - 12, 8, 12 + (bass >> 6), cDark);
        /* Tall hollow O-mouth */
        th_fill_ellipse(fb, cx, gy + 16, 10 + ((voice * 7) >> 8), 7 + ((voice * 22) >> 8), cDark);
    }
}

/* ============================================================================
 * LAYER 3: DESK (K2: 1..8) — Foreground desk overlapping Host's lower torso
 * ============================================================================ */
static void th_draw_desk(uint16_t *fb, uint8_t opt, uint32_t tk, const viz_frame_t *f,
                         const viz_scene_ctx_t *ctx, const viz_world_colors_t *wc) {
    int dy = 172;
    uint16_t c     = wc->c_bg;
    uint16_t cAcc  = wc->c_viz;
    uint16_t cDark = wc->bd_top;
    uint16_t cFill = rgb565_lerp(cDark, c, 72);

    if (opt == 1u) { /* 1. News Desk */
        gfx_fill_rect(fb, 12, dy, 216, 68, cFill);
        gfx_draw_rect(fb, 12, dy, 216, 68, c);
        gfx_fill_rect(fb, 22, dy + 18, 196, 6, cAcc);
        gfx_fill_rect(fb, 54, dy - 6, 34, 6, c);
        gfx_draw_line(fb, 150, dy, 138, dy - 22, c, false);
        gfx_fill_circle(fb, 136, dy - 24, 5, cAcc);
    } else if (opt == 2u) { /* 2. DJ Booth */
        gfx_fill_rect(fb, 8, dy, 224, 68, cFill);
        gfx_draw_rect(fb, 8, dy, 224, 68, c);
        for (int p = 0; p < 2; p++) {
            int px = (p == 0) ? 56 : 184;
            int py = dy + 30;
            gfx_fill_circle(fb, px, py, 24, cDark);
            gfx_draw_circle(fb, px, py, 24, c, false);
            uint8_t ang = (uint8_t)(tk * 6u);
            gfx_fill_circle(fb, px + ((gfx_cos8(ang) * 14) >> 7), py + ((gfx_sin8(ang) * 14) >> 7), 4, cAcc);
            gfx_fill_circle(fb, px, py, 4, cAcc);
        }
        for (int i = 0; i < 6; i++) {
            uint8_t b = apply_gain(f->bands[i * 2], ctx->master_gain);
            int bh = 8 + ((int)b * 40) / 255;
            gfx_fill_rect(fb, 94 + i * 9, dy + 56 - bh, 6, bh, (i == 2 || i == 3) ? cAcc : c);
        }
    } else if (opt == 3u) { /* 3. Synth Console */
        gfx_fill_rect(fb, 8, dy, 224, 68, cFill);
        gfx_draw_rect(fb, 8, dy, 224, 68, c);
        gfx_fill_rect(fb, 20, dy + 6, 52, 12, cAcc);
        for (int i = 0; i < 6; i++) gfx_fill_circle(fb, 96 + i * 20, dy + 12, 4, c);
        for (int i = 0; i < 14; i++) {
            uint8_t b = apply_gain(f->bands[i], ctx->master_gain);
            gfx_fill_rect(fb, 16 + i * 15, dy + 24, 13, 36, (b > 130u) ? cAcc : c);
        }
        for (int i = 0; i < 13; i++) {
            if ((i % 7) != 2 && (i % 7) != 6) gfx_fill_rect(fb, 26 + i * 15, dy + 24, 8, 21, cDark);
        }
    } else if (opt == 4u) { /* 4. Podium */
        gfx_fill_rect(fb, 70, dy - 4, 92, 74, cFill);
        gfx_draw_rect(fb, 70, dy - 4, 92, 74, c);
        gfx_fill_rect(fb, 62, dy - 8, 108, 8, c);
        gfx_fill_circle(fb, 116, dy + 28, 12 + (f->beat_pulse >> 6), cAcc);
        gfx_draw_line(fb, 84, dy - 8, 102, dy - 26, c, false);
        gfx_draw_line(fb, 148, dy - 8, 130, dy - 26, c, false);
        gfx_fill_circle(fb, 102, dy - 26, 4, cAcc);
        gfx_fill_circle(fb, 130, dy - 26, 4, cAcc);
    } else if (opt == 5u) { /* 5. Bar Counter */
        gfx_fill_rect(fb, 0, dy, 240, 68, cFill);
        gfx_hline(fb, 0, 239, dy, c);
        gfx_fill_rect(fb, 0, dy + 8, 240, 5, cAcc);
        /* Martini glass */
        th_fill_tri(fb, 38, dy - 26, 66, dy - 26, 52, dy - 10, cAcc);
        gfx_vline(fb, 52, dy - 10, dy, cAcc);
        gfx_hline(fb, 44, 60, dy - 1, cAcc);
        /* Twin bottles */
        gfx_fill_rect(fb, 174, dy - 22, 10, 22, c);
        gfx_fill_rect(fb, 177, dy - 32, 4, 10, c);
        gfx_fill_rect(fb, 192, dy - 22, 10, 22, cAcc);
        gfx_fill_rect(fb, 195, dy - 32, 4, 10, cAcc);
    } else if (opt == 6u) { /* 6. Arcade Cabinet */
        gfx_fill_rect(fb, 6, dy, 228, 68, cFill);
        gfx_draw_rect(fb, 6, dy, 228, 68, c);
        int tilt = (gfx_sin8((uint8_t)(tk * 8u)) * (5 + (g_th_bass >> 5))) >> 7;
        gfx_draw_line(fb, 58, dy + 24, 58 + tilt, dy - 4, c, false);
        gfx_draw_line(fb, 59, dy + 24, 59 + tilt, dy - 4, c, false);
        gfx_fill_circle(fb, 58 + tilt, dy - 6, 9, cAcc);
        for (int i = 0; i < 6; i++) {
            int bx = 108 + (i % 3) * 28;
            int by = dy + ((i < 3) ? 20 : 42);
            uint8_t b = apply_gain(f->bands[i * 2], ctx->master_gain);
            th_fill_ellipse(fb, bx, by, 9, 5, (b > 110u) ? cAcc : c);
        }
    } else if (opt == 7u) { /* 7. Control Panel */
        gfx_fill_rect(fb, 4, dy, 232, 68, cFill);
        gfx_draw_rect(fb, 4, dy, 232, 68, c);
        gfx_fill_circle(fb, 46, dy + 34, 22, cDark);
        gfx_draw_circle(fb, 46, dy + 34, 22, cAcc, false);
        uint8_t ra = (uint8_t)(tk * 5u);
        gfx_draw_line(fb, 46, dy + 34, 46 + ((gfx_cos8(ra) * 20) >> 7), dy + 34 + ((gfx_sin8(ra) * 20) >> 7), cAcc, false);
        for (int i = 0; i < 8; i++) {
            int bx = 84 + (i % 4) * 20;
            int by = dy + ((i < 4) ? 14 : 38);
            bool on = (((tk >> 4) + (uint32_t)i) % 3u == 0u) || apply_gain(f->bands[i * 2], ctx->master_gain) > 130u;
            gfx_fill_rect(fb, bx, by, 14, 14, on ? cAcc : c);
        }
        for (int i = 0; i < 2; i++) {
            int lx = 182 + i * 24;
            int pos = (gfx_sin8((uint8_t)(tk * 3u + (uint32_t)(i * 80))) * 14) >> 7;
            gfx_fill_rect(fb, lx, dy + 12, 6, 44, cDark);
            gfx_fill_rect(fb, lx - 5, dy + 30 + pos, 16, 8, cAcc);
        }
    } else if (opt == 8u) { /* 8. Cauldron Altar */
        gfx_fill_rect(fb, 6, dy + 4, 228, 64, cFill);
        gfx_draw_rect(fb, 6, dy + 4, 228, 64, c);
        gfx_fill_circle(fb, 116, dy + 10, 30, cDark);
        gfx_draw_circle(fb, 116, dy + 10, 30, c, false);
        gfx_fill_rect(fb, 90, dy - 10, 52, 7, cAcc);
        for (int i = 0; i < 5; i++) {
            int p = (int)((tk * 2u + (uint32_t)(i * 21)) % 42u);
            int bx = 96 + (int)(th_hash((uint32_t)(i * 17)) % 40u);
            gfx_fill_circle(fb, bx, dy - 12 - p, 2 + (42 - p) / 14, cAcc);
        }
        for (int s = 0; s < 2; s++) {
            int sx = (s == 0) ? 38 : 196;
            gfx_fill_rect(fb, sx - 5, dy - 18, 10, 22, c);
            th_fill_ellipse(fb, sx, dy - 25, 4, 7 + (f->beat_pulse >> 6), cAcc);
        }
    }
}

/* ============================================================================
 * LAYER 4: AD SCREEN (K3: 1..8) — Large Chunky Pixels (Bottom Banner Only)
 * ============================================================================ */
static void th_draw_ad_screen(uint16_t *fb, uint8_t opt, uint32_t tk, const viz_frame_t *f,
                              const viz_world_colors_t *wc) {
    const int cell = 4; /* Big bold 4x4 pixel blocks on 240x240 TFT! */
    const int bh = 8 * cell;
    const int oy = VIZ_DISP_HEIGHT - bh;
    const int total_cols = VIZ_DISP_WIDTH / cell;
    const int badge_w = 13;
    const int text_ox = (badge_w + 1) * cell;
    const int text_cols = total_cols - badge_w - 1;
    uint16_t cFg   = wc->c_viz;
    uint16_t cAlt  = wc->c_main;
    uint16_t cDark = wc->bd_top;
    uint8_t blink  = (uint8_t)((tk >> 4) & 1u);

    /* Bottom chunky-pixel Ad Screen panel + alternating pixel top border */
    th_blend_rect(fb, 0, oy - cell, VIZ_DISP_WIDTH, bh + cell, cDark, 232);
    uint16_t fcol = blink ? cFg : cAlt;
    for (int x = 0; x < total_cols; x++) {
        if ((x + blink) & 1) {
            gfx_fill_rect(fb, x * cell, oy - cell, cell - 1, cell - 1, fcol);
        }
    }
    gfx_fill_rect(fb, badge_w * cell, oy, cell - 1, bh, cFg);

    /* Left chunky pixel badge/icon */
    if (opt == 1u) { /* BUY NOW! */
        th_draw_px_text(fb, blink ? "$$$" : "BUY", 1, 2, cell, 0, oy, blink ? cAlt : cFg, badge_w);
    } else if (opt == 2u) { /* BREAKING NEWS */
        if (blink || f->beat_pulse > 120u) {
            gfx_fill_rect(fb, cell, oy + cell, 11 * cell, 6 * cell, cFg);
            th_draw_px_text(fb, "HOT", 1, 2, cell, 0, oy, cDark, badge_w);
        } else {
            th_draw_px_text(fb, "HOT", 1, 2, cell, 0, oy, cFg, badge_w);
        }
    } else if (opt == 3u) { /* OBEY */
        static const char *const k_eye_open[5]  = { "..######..", ".##....##.", "##..##..##", ".##....##.", "..######.." };
        static const char *const k_eye_blink[5] = { "..........", "..........", "##########", "..........", ".........." };
        th_draw_px_sprite(fb, (f->beat_pulse > 175u) ? k_eye_blink : k_eye_open, 5, 1, 2, cell, 0, oy, cAlt);
    } else if (opt == 4u) { /* FREE PIZZA */
        static const char *const k_pizza[5] = { "....#....", "...###...", "..##.##..", ".#######.", "#########" };
        th_draw_px_sprite(fb, k_pizza, 5, 2, 2, cell, 0, oy, blink ? cAlt : cFg);
    } else if (opt == 5u) { /* CALL 555 */
        static const char *const k_phone[5] = { ".#######.", "##.....##", "..#####..", ".#######.", "#########" };
        th_draw_px_sprite(fb, k_phone, 5, 2, 2, cell, 0, oy, blink ? cFg : cAlt);
    } else if (opt == 6u) { /* TEST PATTERN */
        uint16_t bcols[6] = { cFg, cAlt, wc->c_bg, wc->c_mid, wc->c_far, cFg };
        for (int i = 0; i < 6; i++) {
            gfx_fill_rect(fb, (1 + i * 2) * cell, oy + cell, cell * 2, cell * 6, bcols[(i + (int)(tk >> 5)) % 6]);
        }
    } else if (opt == 7u) { /* SODA POP */
        static const char *const k_can[5] = { ".####.", "######", "##..##", "######", ".####." };
        th_draw_px_sprite(fb, k_can, 5, 3, 2, cell, 0, oy, cFg);
        int by = (int)((tk >> 3) & 1u);
        gfx_fill_rect(fb, (4 + by) * cell, oy + by * cell, cell - 1, cell - 1, cAlt);
    } else if (opt == 8u) { /* VOTE YES */
        static const char *const k_chk[5] = { "......#", ".....##", "#...##.", "##.##..", ".###..." };
        th_draw_px_sprite(fb, k_chk, 5, 3, 2, cell, 0, oy, blink ? cAlt : cFg);
    }

    /* Scrolling chunky-pixel broadcast marquee */
    static const char *const k_tickers[9] = {
        "",
        "BUY NOW! * BIG SALE! * $$$ * ",
        "BREAKING NEWS * LIVE * ",
        "OBEY * STAY TUNED * ",
        "FREE PIZZA * CALL NOW * ",
        "CALL 555-0199 * LIVE * ",
        "TEST PATTERN * STAND BY * ",
        "DRINK FIZZ! * SODA POP! * ",
        "VOTE YES! * VOTE NOW! * ",
    };
    const char *tmsg = k_tickers[opt];
    int tspan = (int)strlen(tmsg) * 4;
    if (tspan > 0) {
        int off = (int)((tk >> 1) % (uint32_t)tspan);
        for (int rep = -off; rep < text_cols + tspan; rep += tspan) {
            th_draw_px_text(fb, tmsg, rep, 2, cell, text_ox, oy, blink ? cFg : cAlt, text_cols);
        }
    }
}

/* ============================================================================
 * LAYER 5 (Front): ATMOSPHERE (K5: 1..8, modulated by K7 Opacity)
 * ============================================================================ */
static void th_draw_atmosphere(uint16_t *fb, uint8_t opt, uint32_t tk, const viz_frame_t *f,
                               uint8_t opac, const viz_world_colors_t *wc) {
    if (opac < 4u) return;
    uint16_t c  = wc->c_mid;
    uint16_t c2 = wc->c_main;

    if (opt == 1u) { /* Smoke */
        for (int i = 0; i < 12; i++) {
            uint32_t h = th_hash((uint32_t)(i * 29 + 5));
            int p = (int)((tk + (h % 240u)) % 240u);
            int x = (int)((h >> 8) % 240u) + ((gfx_sin8((uint8_t)(tk * 2u + (uint32_t)(i * 21))) * 14) >> 7);
            int y = 248 - p;
            int rad = 10 + (p / 12);
            uint8_t a = (uint8_t)(((uint32_t)(240 - p) * (uint32_t)opac) / 680u);
            th_blend_circle(fb, x, y, rad, c, a);
        }
    } else if (opt == 2u) { /* Wind & Leaves */
        uint16_t wc_col = rgb565_scale(c, opac);
        for (int i = 0; i < 5; i++) {
            int x = th_wrap((int)(tk * 4u + (uint32_t)(i * 68)), 300) - 40;
            int y = 28 + i * 38;
            gfx_draw_line(fb, x, y, x + 42, y - 5, wc_col, true);
        }
        for (int i = 0; i < 10; i++) {
            uint32_t h = th_hash((uint32_t)(i * 31 + 3));
            int x = th_wrap((int)(tk * 3u + (h % 240u)), 256) - 8;
            int y = th_wrap((int)((h >> 8) % 240u) + ((gfx_sin8((uint8_t)(tk * 3u + (uint32_t)(i * 33))) * 12) >> 7), 240);
            th_fill_ellipse(fb, x, y, 5, 2, wc_col);
        }
    } else if (opt == 3u) { /* Rain */
        uint16_t rc = rgb565_scale(c, opac);
        for (int i = 0; i < 28; i++) {
            uint32_t h = th_hash((uint32_t)(i * 19 + 7));
            int x = th_wrap((int)(h % 240u) - (int)(tk * 2u), 240);
            int y = th_wrap((int)((h >> 8) % 240u) + (int)(tk * 6u), 240);
            gfx_draw_line(fb, x, y, x - 4, y + 12, rc, true);
        }
    } else if (opt == 4u) { /* Confetti */
        for (int i = 0; i < 22; i++) {
            uint32_t h = th_hash((uint32_t)(i * 17 + 13));
            int x = th_wrap((int)(h % 240u) + ((gfx_sin8((uint8_t)(tk * 3u + (uint32_t)(i * 19))) * 8) >> 7), 240);
            int y = th_wrap((int)((h >> 8) % 240u) + (int)(tk * (1u + (h & 1u))), 240);
            uint16_t cc = (i % 3 == 0) ? c2 : ((i % 3 == 1) ? wc->c_viz : c);
            th_blend_rect(fb, x, y, 6, 3, cc, opac);
        }
    } else if (opt == 5u) { /* CRT Glitch */
        int bars = 4 + (f->beat_pulse >> 5);
        for (int i = 0; i < bars; i++) {
            uint32_t h = th_hash((uint32_t)((tk >> 2) * 13u + (uint32_t)i * 41u));
            int y = (int)(h % 236u);
            int bh = 2 + (int)((h >> 8) % 6u);
            th_blend_rect(fb, 0, y, 240, bh, (i & 1) ? c2 : c, (uint8_t)(opac >> 1));
        }
    } else if (opt == 6u) { /* Spotlights */
        uint8_t a = (uint8_t)((uint32_t)opac * 52u / 255u);
        for (int i = 0; i < 2; i++) {
            int ox = (i == 0) ? 18 : 222;
            int tx = 120 + ((gfx_sin8((uint8_t)(tk * (2u + (uint32_t)i) + (uint32_t)(i * 96))) * 82) >> 7);
            uint16_t sc = (i == 0) ? c : c2;
            for (int y = 0; y < 240; y += 2) {
                int cx = ox + ((tx - ox) * y) / 240;
                int hw = 4 + (y * 28) / 240;
                th_blend_hline(fb, cx - hw, cx + hw, y, sc, a);
            }
        }
    } else if (opt == 7u) { /* Snow */
        for (int i = 0; i < 28; i++) {
            uint32_t h = th_hash((uint32_t)(i * 23 + 17));
            int x = th_wrap((int)(h % 240u) + ((gfx_sin8((uint8_t)(tk * 2u + (uint32_t)(i * 25))) * 10) >> 7), 240);
            int y = th_wrap((int)((h >> 8) % 240u) + (int)(tk * (1u + (h & 1u))), 240);
            int sr = 2 + (int)((h >> 16) & 1u);
            th_blend_circle(fb, x, y, sr, c2, opac);
        }
    } else if (opt == 8u) { /* Camera Flashes: bigger, brighter starbursts + brief white wash */
        if (f->beat_pulse > 75u || g_th_high > 140u) {
            for (int i = 0; i < TH_MAX_FLASHES; i++) {
                if (g_th_flashes[i].life == 0u) {
                    uint32_t h = th_hash(tk * 37u + (uint32_t)i * 97u);
                    g_th_flashes[i].x = (int16_t)(22 + (h % 196u));
                    g_th_flashes[i].y = (int16_t)(22 + ((h >> 8) % 166u));
                    g_th_flashes[i].life = 16u;
                    break;
                }
            }
        }
        uint8_t wash = 0;
        for (int i = 0; i < TH_MAX_FLASHES; i++) {
            if (g_th_flashes[i].life == 0u) continue;
            if (g_th_flashes[i].life >= 13u) {
                uint8_t w = (uint8_t)((g_th_flashes[i].life - 12u) * 16u);
                if (w > wash) wash = w;
            }
            int r = 28 + (16 - (int)g_th_flashes[i].life) * 4;
            uint8_t fa = (uint8_t)(((uint32_t)g_th_flashes[i].life * (uint32_t)opac) / 16u);
            uint16_t fc = rgb565_scale(0xFFFFu, fa);
            int fx = g_th_flashes[i].x, fy = g_th_flashes[i].y;
            th_blend_circle(fb, fx, fy, (r * 2) / 3, 0xFFFFu, (uint8_t)(fa >> 2));
            th_blend_circle(fb, fx, fy, r / 3, 0xFFFFu, fa);
            th_hline_add(fb, fx - r, fx + r, fy - 1, fc);
            th_hline_add(fb, fx - r, fx + r, fy,     fc);
            th_hline_add(fb, fx - r, fx + r, fy + 1, fc);
            th_vline_add(fb, fx - 1, fy - r, fy + r, fc);
            th_vline_add(fb, fx,     fy - r, fy + r, fc);
            th_vline_add(fb, fx + 1, fy - r, fy + r, fc);
            int d = (r * 7) / 10;
            gfx_draw_line(fb, fx - d, fy - d, fx + d, fy + d, fc, true);
            gfx_draw_line(fb, fx - d, fy + d, fx + d, fy - d, fc, true);
            gfx_draw_line(fb, fx - d + 1, fy - d, fx + d + 1, fy + d, fc, true);
            gfx_draw_line(fb, fx - d + 1, fy + d, fx + d + 1, fy - d, fc, true);
            g_th_flashes[i].life--;
        }
        if (wash > 0u) {
            th_blend_rect(fb, 0, 0, VIZ_DISP_WIDTH, VIZ_DISP_HEIGHT, 0xFFFFu,
                          (uint8_t)(((uint32_t)wash * (uint32_t)opac) >> 8));
        }
    }
}

static void scene_talking_head_render(uint16_t *fb, const viz_frame_t *f, const viz_scene_ctx_t *ctx) {
    uint8_t host_opt = (uint8_t)(((uint16_t)f->params[0] * 9u) >> 8);
    uint8_t desk_opt = (uint8_t)(((uint16_t)f->params[1] * 9u) >> 8);
    uint8_t ad_opt   = (uint8_t)(((uint16_t)f->params[2] * 9u) >> 8);
    uint8_t bd_opt   = (uint8_t)(((uint16_t)f->params[3] * 9u) >> 8);
    uint8_t atmo_opt = (uint8_t)(((uint16_t)f->params[4] * 9u) >> 8);
    uint8_t speed_p  = f->params[5];
    uint8_t opac_p   = f->params[6];
    uint8_t zoom_p   = f->params[7];

    uint32_t step = 64u + ((uint32_t)speed_p * 448u) / 255u; /* Q8: 0.25..2.0 */
    if (f->flags & VIZ_FLAG_LFO_DRIFT) {
        int32_t mod = 256 + ((int32_t)gfx_sin8(ctx->lfo_phase) >> 1);
        step = (step * (uint32_t)mod) >> 8;
    }
    g_th_ticks += step;
    uint32_t tk = g_th_ticks >> 8;

    uint8_t bass_in  = th_band_avg(f, ctx, 0, 2);
    uint8_t voice_in = th_band_avg(f, ctx, 3, 7);
    uint8_t high_in  = th_band_avg(f, ctx, 10, 13);
    uint16_t punch = (f->flags & VIZ_FLAG_BEAT_PUNCH) ? ((uint16_t)f->beat_pulse >> 1) : 0u;
    uint8_t b_tgt = (uint8_t)th_clamp((int)bass_in + (int)punch, 0, 255);
    uint8_t v_tgt = (uint8_t)th_clamp(((int)voice_in * 5) / 4 + ((int)punch * 2) / 3, 0, 255);
    g_th_bass  = (b_tgt > g_th_bass)  ? b_tgt : (uint8_t)(((uint16_t)g_th_bass * 210u) >> 8);
    g_th_voice = (v_tgt > g_th_voice) ? v_tgt : (uint8_t)(((uint16_t)g_th_voice * 190u) >> 8);
    g_th_high  = (high_in > g_th_high) ? high_in : (uint8_t)(((uint16_t)g_th_high * 204u) >> 8);

    viz_world_colors_t wc;
    viz_palette_world_colors(f->palette_id, &wc);

    /* 0. Palette Backdrop Fill */
    th_draw_bg_grad(fb, wc.bd_top, wc.bd_mid, wc.bd_bot);

    /* Strict back-to-front order: Backdrop -> Host -> Desk -> Ad Screen -> Atmosphere */
    if (bd_opt   > 0u) th_draw_backdrop(fb, bd_opt, tk, f, ctx, &wc);
    if (host_opt > 0u) th_draw_host(fb, host_opt, tk, f, ctx, &wc);
    if (desk_opt > 0u) th_draw_desk(fb, desk_opt, tk, f, ctx, &wc);
    if (ad_opt   > 0u) th_draw_ad_screen(fb, ad_opt, tk, f, &wc);
    if (atmo_opt > 0u) th_draw_atmosphere(fb, atmo_opt, tk, f, opac_p, &wc);

    /* Camera Zoom (K8: 50%..200%, 128=100%) */
    gfx_camera_zoom(fb, 120, 120, zoom_p, wc.bd_top, wc.bd_bot);

    /* Subtle CRT scanline texture when FX flag is enabled */
    if (f->flags & VIZ_FLAG_FX_TRAILS) {
        for (int y = 0; y < VIZ_DISP_HEIGHT; y += 3) {
            uint16_t *row = fb + y * VIZ_DISP_WIDTH;
            for (int x = 0; x < VIZ_DISP_WIDTH; x++) {
                row[x] = rgb565_scale(row[x], 218);
            }
        }
    }
}

const viz_scene_t g_scene_talking_head = {
    .name = "TALKING HEAD",
    .param_labels = { "HOST", "DESK", "AD SCRN", "BCKDRP", "ATMO", "SPEED", "OPAC", "ZOOM" },
    .init = scene_talking_head_init,
    .render = scene_talking_head_render
};
