#include "scene_common.h"

/*
 * Scene 0: Vizard Hat — Audio-reactive D3 wizard-hat logo bar visualizer.
 * Pure integer C11 (zero float/double) for M-VAVE FM-1 (240x240 RGB565 TFT).
 *
 * Page 1 (Discrete 8 options each):
 *   K1 Motion   : 3D Carousel, Slide Out, Undulate, Flip Stack, EQ Pulse, Orbit Fan, Accordion, Cascade
 *   K2 Colors   : Cycle Down, Cycle Up, Beat Shift, Palette Map, Logo Classic, Palette Cycle, Audio Heat, Neon Split
 *   K3 Backdrop : Synth Grid, Radial Glow, Starfield, Prism Aura, Scanlines, Pulse Rings, Diag Stripes, Spectrum Wall
 *   K4 Style    : Double Depth, Neon Outline, Split Shade, Ghost Echo, LED Blocks, D3 Extrude, Floor Mirror, Flat Crisp
 * Page 2 (Continuous 0..255):
 *   K5 React    : Audio reactivity (20%..200%)
 *   K6 Speed    : Motion & color-cycle speed (25%..200%)
 *   K7 Gap      : Vertical bar spacing
 *   K8 Scale    : Overall hat scale (50%..200%)
 */

typedef struct {
    int     base_w;
    int     base_r;
    uint8_t mr, mg, mb;
    uint8_t dr, dg, db;
} logo_bar_def_t;

static const logo_bar_def_t k_logo_bars[5] = {
    {  28, 4, 0x52u, 0xF2u, 0xC8u, 0x1Au, 0x9Eu, 0x7Cu }, /* 0: Top Mint */
    {  56, 4, 0x38u, 0xBDu, 0xF8u, 0x0Eu, 0x6Fu, 0xA8u }, /* 1: Cyan */
    {  84, 4, 0xFFu, 0x4Du, 0x8Du, 0xA8u, 0x18u, 0x4Eu }, /* 2: Pink */
    { 112, 4, 0xFFu, 0xB8u, 0x4Du, 0xBDu, 0x6Du, 0x0Au }, /* 3: Amber */
    { 156, 5, 0xC0u, 0x84u, 0xFCu, 0x73u, 0x35u, 0xBAu }, /* 4: Bottom Violet brim */
};

static uint32_t s_phase_q8 = 0u;
static uint32_t s_col_phase_q8 = 0u;
static uint8_t  s_bar_env[5];
static uint8_t  s_bar_peak[5];
static int16_t  s_prev_cx[2][5];
static int16_t  s_prev_cy[2][5];
static int16_t  s_prev_w[2][5];
static int16_t  s_prev_h[2][5];
static uint8_t  s_beat_step = 0u;
static uint8_t  s_prev_beat = 0u;
static uint8_t  s_hist_ready = 0u;

static void logo_init(void) {
    s_phase_q8 = 0u;
    s_col_phase_q8 = 0u;
    s_beat_step = 0u;
    s_prev_beat = 0u;
    s_hist_ready = 0u;
    for (int i = 0; i < 5; i++) {
        s_bar_env[i] = 0u;
        s_bar_peak[i] = 0u;
        s_prev_cx[0][i] = s_prev_cx[1][i] = VIZ_DISP_WIDTH / 2;
        s_prev_cy[0][i] = s_prev_cy[1][i] = VIZ_DISP_HEIGHT / 2;
        s_prev_w[0][i] = s_prev_w[1][i] = (int16_t)k_logo_bars[i].base_w;
        s_prev_h[0][i] = s_prev_h[1][i] = 16;
    }
}

static inline int logo_clamp(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static uint16_t logo_lerp_rgb(uint8_t r0, uint8_t g0, uint8_t b0,
                              uint8_t r1, uint8_t g1, uint8_t b1,
                              uint8_t t) {
    uint8_t r = (uint8_t)((uint32_t)r0 + (((int32_t)r1 - (int32_t)r0) * (int32_t)t) / 255);
    uint8_t g = (uint8_t)((uint32_t)g0 + (((int32_t)g1 - (int32_t)g0) * (int32_t)t) / 255);
    uint8_t b = (uint8_t)((uint32_t)b0 + (((int32_t)b1 - (int32_t)b0) * (int32_t)t) / 255);
    return rgb565(r, g, b);
}

/* Pure integer filled rounded rectangle with optional horizontal shear (skew_q4 = dx per 16 rows) */
static void logo_fill_rrect(uint16_t *fb, int x, int y, int w, int h, int r, int skew_q4, uint16_t col) {
    if (w <= 0 || h <= 0) return;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    int r2 = r * r;
    int half_h = h / 2;
    for (int row = 0; row < h; row++) {
        int py = y + row;
        if ((unsigned)py >= VIZ_DISP_HEIGHT) continue;
        int inset = 0;
        if (r > 0) {
            int dy = 0;
            if (row < r) dy = r - row;
            else if (row >= h - r) dy = row - (h - 1 - r);
            if (dy > 0) {
                int dx = r;
                while (dx > 0 && (dx * dx + dy * dy) > r2) dx--;
                inset = r - dx;
            }
        }
        int sh = ((row - half_h) * skew_q4) >> 4;
        gfx_hline(fb, x + inset + sh, x + w - 1 - inset + sh, py, col);
    }
}

/* Rounded rectangle outline (2px border) */
static void logo_stroke_rrect(uint16_t *fb, int x, int y, int w, int h, int r, int skew_q4, uint16_t col) {
    if (w <= 2 || h <= 2) return;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    int r2 = r * r;
    int half_h = h / 2;
    for (int row = 0; row < h; row++) {
        int py = y + row;
        if ((unsigned)py >= VIZ_DISP_HEIGHT) continue;
        int inset = 0;
        if (r > 0) {
            int dy = 0;
            if (row < r) dy = r - row;
            else if (row >= h - r) dy = row - (h - 1 - r);
            if (dy > 0) {
                int dx = r;
                while (dx > 0 && (dx * dx + dy * dy) > r2) dx--;
                inset = r - dx;
            }
        }
        int sh = ((row - half_h) * skew_q4) >> 4;
        int lx = x + inset + sh;
        int rx = x + w - 1 - inset + sh;
        if (row < 2 || row >= h - 2) {
            gfx_hline(fb, lx, rx, py, col);
        } else {
            gfx_put_pixel(fb, lx, py, col);
            gfx_put_pixel(fb, lx + 1, py, col);
            gfx_put_pixel(fb, rx, py, col);
            gfx_put_pixel(fb, rx - 1, py, col);
        }
    }
}

static void logo_get_bar_colors(int idx, uint8_t color_mode, uint8_t pal_id,
                                uint8_t energy, uint8_t beat, uint8_t shade,
                                uint16_t *out_main, uint16_t *out_dark) {
    uint16_t c_main, c_dark;

    if (color_mode == 0u || color_mode == 1u) {
        /* 0: Cycle Down, 1: Cycle Up — smooth blend across the 5 authentic logo hues */
        uint32_t pos = (s_col_phase_q8 * 5u) >> 8; /* 0..1279 */
        uint32_t slot_q8 = (color_mode == 0u)
            ? (((uint32_t)idx * 256u + 1280u - (pos % 1280u)) % 1280u)
            : (((uint32_t)idx * 256u + (pos % 1280u)) % 1280u);
        int i0 = (int)(slot_q8 >> 8) % 5;
        int i1 = (i0 + 1) % 5;
        uint8_t frac = (uint8_t)(slot_q8 & 0xFFu);
        c_main = logo_lerp_rgb(k_logo_bars[i0].mr, k_logo_bars[i0].mg, k_logo_bars[i0].mb,
                               k_logo_bars[i1].mr, k_logo_bars[i1].mg, k_logo_bars[i1].mb, frac);
        c_dark = logo_lerp_rgb(k_logo_bars[i0].dr, k_logo_bars[i0].dg, k_logo_bars[i0].db,
                               k_logo_bars[i1].dr, k_logo_bars[i1].dg, k_logo_bars[i1].db, frac);
    } else if (color_mode == 2u) {
        /* 2: Beat Shift — step logo hues cleanly on each beat onset */
        int ci = (idx + (int)s_beat_step) % 5;
        c_main = rgb565(k_logo_bars[ci].mr, k_logo_bars[ci].mg, k_logo_bars[ci].mb);
        c_dark = rgb565(k_logo_bars[ci].dr, k_logo_bars[ci].dg, k_logo_bars[ci].db);
    } else if (color_mode == 3u) {
        /* 3: Palette Map — map 5 bars across active ALGO palette */
        uint8_t pt = (uint8_t)(64u + idx * 44u);
        c_main = viz_palette_sample(pal_id, pt);
        c_dark = rgb565_scale(c_main, 132u);
    } else if (color_mode == 5u) {
        /* 5: Palette Cycle — scroll 5 bars smoothly through active ALGO palette */
        uint8_t pt = (uint8_t)((60u + idx * 38u + ((s_col_phase_q8 >> 1) & 0xFFu)) & 0xFFu);
        if (pt < 48u) pt = (uint8_t)(48u + (48u - pt));
        c_main = viz_palette_sample(pal_id, pt);
        c_dark = rgb565_scale(c_main, 128u);
    } else if (color_mode == 6u) {
        /* 6: Audio Heat — logo hues brighten toward hot white/gold on band peaks */
        c_main = rgb565(k_logo_bars[idx].mr, k_logo_bars[idx].mg, k_logo_bars[idx].mb);
        c_dark = rgb565(k_logo_bars[idx].dr, k_logo_bars[idx].dg, k_logo_bars[idx].db);
        uint8_t heat = (uint8_t)logo_clamp(((int)energy * 190) / 255 + (beat >> 2), 0, 220);
        c_main = rgb565_lerp(c_main, rgb565(255u, 248u, 210u), heat);
        c_dark = rgb565_lerp(c_dark, c_main, (uint8_t)(heat >> 1));
    } else if (color_mode == 7u) {
        /* 7: Neon Split — high-contrast alternating duotone from active ALGO palette */
        uint8_t p_a = (idx & 1) ? 236u : 96u;
        uint8_t p_b = (idx & 1) ? 96u : 236u;
        c_main = viz_palette_sample(pal_id, p_a);
        if (beat > 120u) c_main = rgb565_lerp(c_main, viz_palette_sample(pal_id, p_b), (uint8_t)((beat - 120u) << 1));
        c_dark = rgb565_scale(viz_palette_sample(pal_id, p_b), 120u);
    } else {
        /* 4: Logo Classic — exact Mint / Cyan / Pink / Amber / Violet D3 logo colors */
        c_main = rgb565(k_logo_bars[idx].mr, k_logo_bars[idx].mg, k_logo_bars[idx].mb);
        c_dark = rgb565(k_logo_bars[idx].dr, k_logo_bars[idx].dg, k_logo_bars[idx].db);
    }

    /* Subtle ALGO palette bearing on logo-hue modes: tints D3 shadow & beat highlight
     * so spinning ALGO visibly warms/cools the hat while keeping the 5 logo hues iconic. */
    if (color_mode != 3u && color_mode != 5u && color_mode != 7u) {
        uint16_t pal_hi  = viz_palette_sample(pal_id, (uint8_t)(190u + idx * 14u));
        uint16_t pal_mid = viz_palette_sample(pal_id, (uint8_t)(108u + idx * 18u));
        uint8_t main_mix = (uint8_t)(34u + ((uint16_t)beat * 44u) / 255u);
        c_main = rgb565_lerp(c_main, pal_hi, main_mix);
        c_dark = rgb565_lerp(c_dark, rgb565_scale(pal_mid, 148u), 72u);
    }

    if (shade < 255u) {
        c_main = rgb565_scale(c_main, shade);
        c_dark = rgb565_scale(c_dark, shade);
    }
    *out_main = c_main;
    *out_dark = c_dark;
}

static void logo_draw_backdrop(uint16_t *fb, uint8_t bg_mode, uint8_t pal_id,
                               const viz_frame_t *f, uint8_t master_gain,
                               uint8_t energy, uint8_t beat, bool trails) {
    (void)trails;
    uint16_t slate = rgb565(8u, 13u, 19u);
    uint16_t pal_lo  = viz_palette_sample(pal_id, 52u);
    uint16_t pal_mid = viz_palette_sample(pal_id, 140u);
    uint16_t acc     = viz_palette_sample(pal_id, 212u);
    uint16_t acc_dim = rgb565_scale(acc, 64u);
    uint16_t base    = rgb565_lerp(slate, rgb565_scale(pal_lo, 58u), 120u);

    if (bg_mode == 3u) {
        /* 3: Prism Aura (boot default) — rich ALGO-tinted vertical twilight + pulsing prism halo & horizon gleam */
        uint16_t top_c = rgb565_lerp(rgb565(6u, 9u, 15u), rgb565_scale(pal_lo, 62u), 115u);
        uint16_t mid_c = rgb565_lerp(rgb565(12u, 20u, 30u), rgb565_scale(pal_mid, 96u), (uint8_t)(120u + (energy >> 2)));
        for (int y = 0; y < VIZ_DISP_HEIGHT; y++) {
            int dy = y - 120;
            if (dy < 0) dy = -dy;
            uint8_t t = (uint8_t)(255u - (uint32_t)(dy * 255) / 120u);
            uint16_t rc = rgb565_lerp(top_c, mid_c, (uint8_t)(((uint32_t)t * t) >> 8));
            gfx_hline(fb, 0, VIZ_DISP_WIDTH - 1, y, rc);
        }
        /* Layered ALGO radial aura behind the hat */
        int aura_r = 78 + ((int)energy * 32) / 255 + (beat >> 3);
        for (int step = 4; step >= 1; step--) {
            int r = (aura_r * step) / 4;
            uint16_t tint = (step >= 3) ? pal_mid : acc;
            uint8_t a = (uint8_t)(26u + (5 - step) * 18u + (beat >> 4));
            gfx_fill_circle(fb, 120, 120, r, rgb565_lerp(mid_c, tint, a));
        }
        /* Crisp pulsing nested prism diamonds + subtle bass shimmer line */
        int dr = 56 + ((int)energy * 26) / 255 + (beat >> 3);
        gfx_draw_diamond(fb, 120, 120, dr + 26, dr + 10, rgb565_scale(pal_mid, (uint8_t)(88u + (beat >> 2))), false);
        gfx_draw_diamond(fb, 120, 120, dr, dr - 8, rgb565_scale(acc, (uint8_t)(108u + (beat >> 2))), false);
        int sh_y = 186;
        int sh_hw = 58 + ((int)energy * 52) / 255;
        gfx_hline(fb, 120 - sh_hw, 120 + sh_hw, sh_y, rgb565_scale(acc, (uint8_t)(90u + (beat >> 1))));
        return;
    }

    gfx_clear(fb, base);

    if (bg_mode == 0u) {
        /* 0: Synth Grid — scrolling retro perspective horizon floor */
        int hy = 136;
        uint16_t sky_glow = rgb565_scale(acc, (uint8_t)(40u + (beat >> 2)));
        for (int y = hy - 22; y < hy; y++) {
            uint8_t a = (uint8_t)(((y - (hy - 22)) * 255) / 22);
            gfx_hline(fb, 0, VIZ_DISP_WIDTH - 1, y, rgb565_lerp(base, sky_glow, a));
        }
        gfx_hline(fb, 0, VIZ_DISP_WIDTH - 1, hy, rgb565_scale(acc, (uint8_t)(128u + (beat >> 1))));
        /* Radiating perspective lines */
        for (int i = -6; i <= 6; i++) {
            int bx = 120 + i * 44;
            gfx_draw_line(fb, 120 + i * 6, hy, bx, VIZ_DISP_HEIGHT - 1, acc_dim, false);
        }
        /* Scrolling horizontal grid lines with quadratic depth spacing */
        int scroll = (int)((s_phase_q8 >> 3) & 31u);
        for (int k = 0; k < 8; k++) {
            int p = k * 32 + scroll; /* 0..255 */
            int dy = (p * p * 104) >> 16;
            int y = hy + 2 + dy;
            if (y < VIZ_DISP_HEIGHT) {
                uint8_t br = (uint8_t)(48u + (p >> 2));
                gfx_hline(fb, 0, VIZ_DISP_WIDTH - 1, y, rgb565_scale(acc, br));
            }
        }
    } else if (bg_mode == 1u) {
        /* 1: Radial Glow — pulsing multi-ring aura behind the hat */
        int max_r = 76 + ((int)energy * 36) / 255 + (beat >> 3);
        for (int step = 5; step >= 1; step--) {
            int r = (max_r * step) / 5;
            uint8_t br = (uint8_t)(22u + (6 - step) * 18u + (beat >> 4));
            uint16_t rc = rgb565_lerp(base, acc, br);
            gfx_fill_circle(fb, 120, 120, r, rc);
        }
    } else if (bg_mode == 2u) {
        /* 2: Starfield — 3-layer drifting stars */
        int scroll = (int)(s_phase_q8 >> 4);
        for (int s = 0; s < 42; s++) {
            uint32_t h = (uint32_t)s * 2654435761u;
            int layer = (s % 3) + 1;
            int sx = (int)((h >> 16) % VIZ_DISP_WIDTH);
            int sy = (int)(((h >> 8) + (uint32_t)(scroll * layer)) % VIZ_DISP_HEIGHT);
            uint32_t tw = 80u + (uint32_t)layer * 45u + (((uint32_t)energy * (uint32_t)layer) >> 3);
            uint16_t sc = rgb565_lerp(acc, rgb565(255u, 255u, 255u), 120u);
            sc = rgb565_scale(sc, (uint8_t)(tw > 255u ? 255u : tw));
            gfx_put_pixel(fb, sx, sy, sc);
            if (layer == 3) {
                gfx_put_pixel(fb, sx + 1, sy, sc);
                if (beat > 90u) gfx_put_pixel(fb, sx, sy + 1, sc);
            }
        }
    } else if (bg_mode == 4u) {
        /* 4: Scanlines — CRT phosphor wave bands */
        int ph = (int)(s_phase_q8 >> 4);
        for (int y = 0; y < VIZ_DISP_HEIGHT; y += 3) {
            int8_t w = gfx_sin8((uint8_t)(y * 2 - ph));
            uint8_t br = (uint8_t)logo_clamp(26 + ((w + 128) >> 3) + (energy >> 3), 12, 110);
            gfx_hline(fb, 0, VIZ_DISP_WIDTH - 1, y, rgb565_lerp(base, acc, br));
        }
    } else if (bg_mode == 5u) {
        /* 5: Pulse Rings — expanding concentric beat rings */
        int shift = (int)((s_phase_q8 >> 4) % 36u);
        for (int k = 0; k < 5; k++) {
            int r = 14 + k * 36 + shift;
            if (r > 155) continue;
            uint8_t fade = (uint8_t)logo_clamp(160 - r + (beat >> 2), 20, 180);
            gfx_draw_circle(fb, 120, 120, r, rgb565_scale(acc, fade), false);
        }
    } else if (bg_mode == 6u) {
        /* 6: Diag Stripes — scrolling synthwave diagonal bands */
        int off = (int)(s_phase_q8 >> 4);
        uint16_t stripe = rgb565_lerp(base, acc, (uint8_t)(42u + (energy >> 3)));
        for (int y = 0; y < VIZ_DISP_HEIGHT; y += 2) {
            uint16_t *row = fb + y * VIZ_DISP_WIDTH;
            for (int x = 0; x < VIZ_DISP_WIDTH; x++) {
                if (((x + y + off) & 31) < 10) {
                    row[x] = stripe;
                }
            }
        }
    } else {
        /* 7: Spectrum Wall — 16-column dark-tinted EQ bars behind the hat */
        int bw = VIZ_DISP_WIDTH / 16;
        for (int b = 0; b < 16; b++) {
            uint8_t v = apply_gain(f->bands[b], master_gain);
            int bh = 12 + ((int)v * 180) / 255;
            uint16_t col = rgb565_scale(viz_palette_sample(pal_id, (uint8_t)(80u + b * 10u)), 76u);
            gfx_fill_rect(fb, b * bw + 2, VIZ_DISP_HEIGHT - bh, bw - 4, bh, col);
        }
    }
}

static void logo_draw_styled_bar(uint16_t *fb, int cx, int cy, int w, int h, int r, int skew_q4,
                                 int off_x, int off_y, uint8_t style,
                                 uint16_t c_main, uint16_t c_dark,
                                 int bar_idx, uint8_t energy, uint8_t beat) {
    if (w < 4) w = 4;
    if (h < 2) h = 2;
    int x = cx - w / 2;
    int y = cy - h / 2;

    if (style == 0u) {
        /* 0: Double Depth — twin stacked D3 shadow layers */
        uint16_t c_deep = rgb565_scale(c_dark, 140u);
        logo_fill_rrect(fb, x + (off_x * 3) / 2, y + (off_y * 3) / 2, w, h, r, skew_q4, c_deep);
        logo_fill_rrect(fb, x + (off_x * 3) / 4, y + (off_y * 3) / 4, w, h, r, skew_q4, c_dark);
        logo_fill_rrect(fb, x, y, w, h, r, skew_q4, c_main);
    } else if (style == 1u) {
        /* 1: Neon Outline — glowing border + dark tinted core */
        logo_stroke_rrect(fb, x + off_x, y + off_y, w, h, r, skew_q4, c_dark);
        logo_fill_rrect(fb, x, y, w, h, r, skew_q4, rgb565_scale(c_dark, 72u));
        logo_stroke_rrect(fb, x, y, w, h, r, skew_q4, c_main);
    } else if (style == 2u) {
        /* 2: Split Shade — D3 extrusion + top-lit / bottom-shaded front face */
        logo_fill_rrect(fb, x + off_x, y + off_y, w, h, r, skew_q4, c_dark);
        logo_fill_rrect(fb, x, y, w, h, r, skew_q4, c_main);
        int top_h = h / 2;
        if (top_h > 1) {
            uint16_t c_hi = rgb565_lerp(c_main, rgb565(255u, 255u, 255u), 76u);
            logo_fill_rrect(fb, x + 2, y + 1, w - 4, top_h - 1, r > 1 ? r - 1 : 0, skew_q4, c_hi);
        }
    } else if (style == 3u) {
        /* 3: Ghost Echo — 2 trailing echo copies + crisp D3 front bar */
        if (s_hist_ready) {
            for (int g = 1; g >= 0; g--) {
                uint8_t ga = (g == 1) ? 68u : 120u;
                int gw = s_prev_w[g][bar_idx];
                int gh = s_prev_h[g][bar_idx];
                logo_fill_rrect(fb, s_prev_cx[g][bar_idx] - gw / 2, s_prev_cy[g][bar_idx] - gh / 2,
                                gw, gh, r, 0, rgb565_scale(c_main, ga));
            }
        }
        logo_fill_rrect(fb, x + off_x, y + off_y, w, h, r, skew_q4, c_dark);
        logo_fill_rrect(fb, x, y, w, h, r, skew_q4, c_main);
    } else if (style == 4u) {
        /* 4: LED Blocks — chunky segmented VU-meter LED cells */
        int cell = 10;
        int n = logo_clamp(w / cell, 2, 20);
        int gap = 2;
        int seg_w = (w - (n - 1) * gap) / n;
        if (seg_w < 3) seg_w = 3;
        int total = n * seg_w + (n - 1) * gap;
        int sx0 = cx - total / 2;
        int lit_half = n / 2;
        for (int s = 0; s < n; s++) {
            int sx = sx0 + s * (seg_w + gap);
            int dist = (s < lit_half) ? (lit_half - 1 - s) : (s - lit_half);
            bool is_tip = (dist >= lit_half - 1) && (energy > 110u || beat > 100u);
            uint16_t sc = is_tip ? rgb565_lerp(c_main, rgb565(255u, 255u, 255u), 150u) : c_main;
            logo_fill_rrect(fb, sx + (off_x >> 1), y + (off_y >> 1), seg_w, h, 2, 0, c_dark);
            logo_fill_rrect(fb, sx, y, seg_w, h, 2, 0, sc);
        }
    } else if (style == 7u) {
        /* 7: Flat Crisp — bold flat bar + bright specular tip glints */
        logo_fill_rrect(fb, x, y, w, h, r, skew_q4, c_main);
        if (w > 18 && h >= 6) {
            uint16_t gl = rgb565_lerp(c_main, rgb565(255u, 255u, 255u), (uint8_t)(120u + (beat >> 2)));
            gfx_fill_rect(fb, x + 3, y + 2, 3, h - 4, gl);
            gfx_fill_rect(fb, x + w - 6, y + 2, 3, h - 4, gl);
        }
    } else {
        /* 5: D3 Extrude (boot default) & 6: Floor Mirror (reflection drawn in render pass) */
        logo_fill_rrect(fb, x + off_x, y + off_y, w, h, r, skew_q4, c_dark);
        logo_fill_rrect(fb, x, y, w, h, r, skew_q4, c_main);
    }
}

static void logo_render(uint16_t *fb, const viz_frame_t *f, const viz_scene_ctx_t *ctx) {
    uint8_t motion_mode = (uint8_t)(((uint16_t)f->params[0] * 8u) >> 8);
    uint8_t color_mode  = (uint8_t)(((uint16_t)f->params[1] * 8u) >> 8);
    uint8_t bg_mode     = (uint8_t)(((uint16_t)f->params[2] * 8u) >> 8);
    uint8_t style_mode  = (uint8_t)(((uint16_t)f->params[3] * 8u) >> 8);

    /* Continuous Page 2 knobs: K5 React, K6 Speed, K7 Gap, K8 Scale */
    int react_pct = 20 + ((int)f->params[4] * 180) / 255;       /* 20..200% */
    int speed_pct = 25 + ((int)f->params[5] * 175) / 255;       /* 25..200% */
    int gap_px    = 3 + ((int)f->params[6] * 13) / 255;         /* 3..16px (64 -> 6px, crisp logo spacing!) */
    int scale_pct = (f->params[7] <= 128u)
        ? (50 + ((int)f->params[7] * 50) / 128)
        : (100 + (((int)f->params[7] - 128) * 100) / 127);      /* 50..200% (128 -> 100%) */

    uint8_t energy = effective_energy(f, ctx);
    uint8_t beat   = (f->flags & VIZ_FLAG_BEAT_PUNCH) ? f->beat_pulse : (uint8_t)(f->beat_pulse >> 1);
    bool    trails = (f->flags & VIZ_FLAG_FX_TRAILS) != 0u;

    /* Advance animation & color phases cleanly in fixed-point Q8 */
    uint32_t dphase = (uint32_t)((speed_pct * 36) / 100);
    if (dphase < 6u) dphase = 6u;
    s_phase_q8 += dphase;
    s_col_phase_q8 += (uint32_t)((speed_pct * 22) / 100 + 4);

    /* Detect rising beat onset for Beat Shift color mode */
    if (beat > 140u && s_prev_beat <= 140u) {
        s_beat_step = (uint8_t)((s_beat_step + 1u) % 5u);
    }
    s_prev_beat = beat;

    /* Map 16 FFT bands -> 5 stacked wizard-hat bars (top=highs, bottom brim=bass) */
    static const uint8_t k_b0[5] = { 12, 9, 6, 3, 0 };
    static const uint8_t k_b1[5] = { 15, 11, 8, 5, 2 };
    for (int i = 0; i < 5; i++) {
        uint32_t sum = 0u;
        uint32_t cnt = (uint32_t)(k_b1[i] - k_b0[i] + 1u);
        for (uint8_t b = k_b0[i]; b <= k_b1[i]; b++) {
            sum += apply_gain(f->bands[b], ctx->master_gain);
        }
        int lvl = (int)(sum / cnt);
        /* Give top bars a gentle treble lift & bottom brim a bass beat kick */
        if (i == 0) lvl = (lvl * 135) / 100;
        if (i == 1) lvl = (lvl * 115) / 100;
        if (i == 4) lvl += (beat >> 2);
        if (lvl > 255) lvl = 255;

        if ((uint8_t)lvl >= s_bar_env[i]) {
            s_bar_env[i] = (uint8_t)((s_bar_env[i] + (uint16_t)lvl * 3u) >> 2);
        } else {
            s_bar_env[i] = (uint8_t)((s_bar_env[i] * 7u + (uint16_t)lvl) >> 3);
        }
        if (s_bar_env[i] > s_bar_peak[i]) s_bar_peak[i] = s_bar_env[i];
        else if (s_bar_peak[i] > 3u) s_bar_peak[i] = (uint8_t)(s_bar_peak[i] - 3u);
    }

    /* 1. Draw selected backdrop */
    logo_draw_backdrop(fb, bg_mode, f->palette_id, f, ctx->master_gain, energy, beat, trails);

    /* 2. Compute per-bar transforms according to K1 Motion */
    typedef struct {
        int      idx;
        int      cx;
        int      cy;
        int      w;
        int      h;
        int      r;
        int      skew_q4;
        int      off_x;
        int      off_y;
        int      z_depth; /* Higher = closer to camera (drawn last) */
        uint8_t  shade;
        uint8_t  flip_back;
    } bar_draw_t;

    bar_draw_t bars[5];
    int base_h = (16 * scale_pct) / 100;
    if (base_h < 6) base_h = 6;
    int eff_gap = ((gap_px + 1) * scale_pct) / 100;
    int step_y = base_h + eff_gap;
    int center_y = (style_mode == 6u) ? 94 : 120; /* Lift slightly for Floor Mirror */
    int ph10 = (int)((s_phase_q8 >> 2) & 1023u);

    for (int i = 0; i < 5; i++) {
        bar_draw_t *bd = &bars[i];
        bd->idx = i;
        bd->cx = VIZ_DISP_WIDTH / 2;
        bd->cy = center_y + (i - 2) * step_y;
        bd->skew_q4 = 0;
        bd->z_depth = i * 10;
        bd->shade = 255u;
        bd->flip_back = 0u;

        /* Audio-reactive bar width expansion (preserves stepped wizard-hat silhouette while pulsing like an EQ!) */
        static const int k_grow[5] = { 34, 42, 50, 56, 62 };
        int base_w = ((k_logo_bars[i].base_w * 82) / 100 * scale_pct) / 100;
        int max_grow = (k_grow[i] * scale_pct) / 100;
        int grow = (((int)s_bar_env[i] * max_grow * react_pct) / 25500);
        int beat_kick = (((int)beat * (6 + i * 2) * react_pct) / 25500);
        int cur_w = base_w + grow + beat_kick;
        int cur_h = base_h + (((int)s_bar_env[i] * 2 * react_pct) / 25500);

        int off = (4 * scale_pct + 50) / 100;
        if (off < 2) off = 2;
        bd->off_x = off;
        bd->off_y = off;

        if (motion_mode == 0u) {
            /* 0: 3D Carousel — bars rotate back-to-front with depth sorting & perspective */
            uint16_t a = (uint16_t)((ph10 + i * 205) & 1023);
            int32_t sn = gfx_sin10(a); /* -4096..4096 (vertical orbit) */
            int32_t cs = gfx_cos10(a); /* -4096..4096 (depth Z: +front, -back) */
            int orbit_ry = (step_y * 23) / 10;
            bd->cy = center_y + (int)((sn * orbit_ry) >> 12);
            bd->cx = (VIZ_DISP_WIDTH / 2) + (int)((gfx_sin10((uint16_t)((a * 2u) & 1023u)) * 10) >> 12);
            int persp = 640 + (int)(((cs + 4096) * 440) >> 13); /* 640..1080 (/1000) */
            cur_w = (cur_w * persp) / 1000;
            cur_h = (cur_h * persp) / 1000;
            bd->z_depth = (int)cs;
            bd->shade = (uint8_t)logo_clamp(108 + (int)(((cs + 4096) * 147) >> 13), 96, 255);
            bd->off_x = (int)((off * persp) / 1000);
            bd->off_y = (int)((off * persp) / 1000);
        } else if (motion_mode == 1u) {
            /* 1: Slide Out — alternating left/right kinetic slide with audio burst */
            uint16_t a = (uint16_t)((ph10 + i * 110) & 1023);
            int dir = (i & 1) ? -1 : 1;
            int32_t sw = gfx_sin10(a);
            int amp = 26 + (((int)s_bar_env[i] * 34 * react_pct) / 25500);
            bd->cx += dir * (int)((sw * amp) >> 12);
            bd->cy += (int)((gfx_cos10((uint16_t)((a * 2u) & 1023u)) * 3) >> 12);
        } else if (motion_mode == 2u) {
            /* 2: Undulate — fluid snake/wave ripple down the hat */
            uint16_t a = (uint16_t)((ph10 + i * 150) & 1023);
            int amp_x = 20 + (((int)s_bar_env[i] * 26 * react_pct) / 25500);
            bd->cx += (int)((gfx_sin10(a) * amp_x) >> 12);
            bd->cy += (int)((gfx_cos10((uint16_t)((a + 128u) & 1023u)) * 7) >> 12);
            cur_w += (int)((gfx_sin10((uint16_t)((a + 256u) & 1023u)) * 12) >> 12);
        } else if (motion_mode == 3u) {
            /* 3: Flip Stack — 3D horizontal tumble/flip card animation */
            uint16_t a = (uint16_t)((ph10 + i * 130) & 1023);
            int32_t cs = gfx_cos10(a);
            int32_t acs = (cs < 0) ? -cs : cs;
            cur_h = (int)((cur_h * acs) >> 12);
            if (cur_h < 3) cur_h = 3;
            if (cs < 0) {
                bd->flip_back = 1u;
                bd->off_y = -off;
                bd->shade = 195u;
            }
            bd->cx += (int)((gfx_sin10(a) * 8) >> 12);
        } else if (motion_mode == 4u) {
            /* 4: EQ Pulse (boot default) — anchored logo hat bars pulsing cleanly to audio */
            int bounce = (((int)beat * 6 * react_pct) / 25500);
            int breath = (int)((gfx_sin10((uint16_t)((ph10 / 2 + i * 90) & 1023)) * 2) >> 12);
            bd->cy += ((i - 2) * bounce) / 3 + breath;
        } else if (motion_mode == 5u) {
            /* 5: Orbit Fan — kinetic mobile swing + tilted shear */
            int32_t sw = gfx_sin10((uint16_t)(ph10 & 1023));
            int32_t cw = gfx_cos10((uint16_t)((ph10 + i * 80) & 1023));
            bd->cx += (i - 2) * (int)((sw * 18) >> 12);
            bd->cy += (i - 2) * (int)((cw * 5) >> 12);
            bd->skew_q4 = (int)((gfx_sin10((uint16_t)((ph10 + i * 64) & 1023)) * (5 + (beat >> 5))) >> 12);
        } else if (motion_mode == 6u) {
            /* 6: Accordion — vertical compress/burst with squash & stretch */
            int32_t sw = gfx_sin10((uint16_t)(ph10 & 1023));
            int spread = ((step_y * (100 + (int)((sw * 42) >> 12) + ((int)beat * 26) / 255)) / 100);
            bd->cy = center_y + (i - 2) * spread;
            /* Squash width wider when compressed, narrower when stretched */
            cur_w = (cur_w * (100 - (int)((sw * 24) >> 12))) / 100;
            cur_h = (cur_h * (100 + (int)((sw * 20) >> 12))) / 100;
        } else {
            /* 7: Cascade — boot-splash style repeating center-out wave */
            int cyc = (ph10 + (4 - i) * 140) & 1023;
            /* Triangle-like smooth expansion envelope 30%..115% */
            int env10 = (cyc < 512) ? (cyc * 2) : ((1023 - cyc) * 2);
            int pct = 28 + (env10 * 82) / 1024;
            cur_w = (cur_w * pct) / 100;
            bd->cy += (int)((gfx_sin10((uint16_t)cyc) * 4) >> 12);
        }

        bd->w = logo_clamp(cur_w, 8, VIZ_DISP_WIDTH - 12);
        bd->h = logo_clamp(cur_h, 3, 44);
        bd->r = (k_logo_bars[i].base_r * scale_pct + 50) / 100;
        if (bd->r < 2) bd->r = 2;
    }

    /* 3. Insertion sort by z_depth (back-to-front painter's order for 3D Carousel!) */
    for (int i = 1; i < 5; i++) {
        bar_draw_t key = bars[i];
        int j = i - 1;
        while (j >= 0 && bars[j].z_depth > key.z_depth) {
            bars[j + 1] = bars[j];
            j--;
        }
        bars[j + 1] = key;
    }

    /* 4. Optional Floor Mirror reflection pass (style 6) */
    if (style_mode == 6u) {
        int floor_y = 172;
        gfx_hline(fb, 16, VIZ_DISP_WIDTH - 17, floor_y,
                  rgb565_scale(viz_palette_sample(f->palette_id, 180u), 90u));
        for (int k = 0; k < 5; k++) {
            const bar_draw_t *bd = &bars[k];
            uint16_t cm, cd;
            logo_get_bar_colors(bd->idx, color_mode, f->palette_id, s_bar_env[bd->idx], beat,
                                (uint8_t)((bd->shade * 72u) >> 8), &cm, &cd);
            int ry = floor_y + ((floor_y - bd->cy) * 65) / 100;
            int rh = (bd->h * 65) / 100;
            if (ry - rh / 2 < VIZ_DISP_HEIGHT && ry > floor_y) {
                logo_fill_rrect(fb, bd->cx - bd->w / 2, ry - rh / 2, bd->w, rh,
                                bd->r > 1 ? bd->r - 1 : 1, -bd->skew_q4, cm);
            }
        }
    }

    /* 5. Draw all 5 styled bars */
    for (int k = 0; k < 5; k++) {
        const bar_draw_t *bd = &bars[k];
        uint16_t cm, cd;
        logo_get_bar_colors(bd->idx, color_mode, f->palette_id, s_bar_env[bd->idx], beat,
                            bd->shade, &cm, &cd);
        if (bd->flip_back) {
            uint16_t tmp = cm;
            cm = rgb565_lerp(cd, rgb565(255u, 255u, 255u), 48u);
            cd = rgb565_scale(tmp, 120u);
        }
        logo_draw_styled_bar(fb, bd->cx, bd->cy, bd->w, bd->h, bd->r, bd->skew_q4,
                             bd->off_x, bd->off_y, style_mode, cm, cd,
                             bd->idx, s_bar_env[bd->idx], beat);
        /* Subtle ALGO-colored top edge specular glint for extra pop */
        if (style_mode != 1u && style_mode != 4u && bd->w > 14 && bd->h >= 8) {
            uint16_t glint = rgb565_lerp(cm, viz_palette_sample(f->palette_id, 244u), (uint8_t)(110u + (beat >> 2)));
            int gx0 = bd->cx - bd->w / 2 + bd->r + 1;
            int gx1 = bd->cx + bd->w / 2 - bd->r - 1;
            if (gx1 > gx0) gfx_hline(fb, gx0, gx1, bd->cy - bd->h / 2 + 1, glint);
        }
    }

    /* 6. Update Ghost Echo ring history */
    for (int i = 0; i < 5; i++) {
        s_prev_cx[1][i] = s_prev_cx[0][i];
        s_prev_cy[1][i] = s_prev_cy[0][i];
        s_prev_w[1][i]  = s_prev_w[0][i];
        s_prev_h[1][i]  = s_prev_h[0][i];
    }
    for (int k = 0; k < 5; k++) {
        int idx = bars[k].idx;
        s_prev_cx[0][idx] = (int16_t)bars[k].cx;
        s_prev_cy[0][idx] = (int16_t)bars[k].cy;
        s_prev_w[0][idx]  = (int16_t)bars[k].w;
        s_prev_h[0][idx]  = (int16_t)bars[k].h;
    }
    s_hist_ready = 1u;
}

const viz_scene_t g_scene_logo = {
    .name = "VIZARD HAT",
    .param_labels = {
        "MOTION", "COLORS", "BACKDROP", "STYLE",
        "REACT",  "SPEED",  "GAP",      "SCALE"
    },
    .init = logo_init,
    .render = logo_render
};
