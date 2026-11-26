#include "scene_common.h"
#include <string.h>

/* ============================================================================
 * Scene 6: Zenith World (Composable 5-Layer Top-Down Vertical Scrolling Scene)
 * Analogous to Horizon World, oriented top-down scrolling north -> south:
 *   K1: Main Character (0=None, 1=Plane, 2=Helicopter, 3=UFO, 4=Phoenix,
 *                       5=Big Bee, 6=Flying Pig, 7=3 Circles, 8=Groover)
 *   K2: Background     (0=None, 1=Monsters, 2=Alien Invaders, 3=Birds, 4=Planes,
 *                       5=Small UFOs, 6=Winged Sheep, 7=Flies, 8=Game of Life)
 *   K3: Troposphere    (0=None, 1=Sparse Clouds, 2=Dense Clouds, 3=Bubbles,
 *                       4=Speed Streaks, 5=Lasers, 6=Explosions, 7=Wind Gusts, 8=Flying Leaves)
 *   K4: Ground         (0=None, 1=Cityscape, 2=Mountains/Rivers, 3=Trees,
 *                       4=Giant Spaceship, 5=Army Vehicles, 6=Wavy Ocean,
 *                       7=Trippy Zig-Zags, 8=Matrix Text)
 *   K5: Visualizer     (0=None, 1=Dual Side Bars, 2=Vert Waveform, 3=Radar Sweep,
 *                       4=Topo Rings, 5=Sonar Ripples, 6=Warp Corridor,
 *                       7=Spectrogram, 8=Energy Grid)
 *   K6: Scroll Speed   (25%..200%)
 *   K7: Atmosphere     (0%..100% Troposphere/Ground intensity)
 *   K8: Overall Theme  (16 cohesive phosphor themes shared with Horizon World)
 * ============================================================================ */

#define ZN_SPEC_ROWS 16
#define ZN_SPEC_COLS 16
#define ZN_MAX_SONAR 6
#define ZN_HERO_X    120
#define ZN_HERO_Y    148

typedef struct {
    uint8_t r;
    uint8_t amp;
} zn_sonar_t;

static uint8_t    g_zn_spec[ZN_SPEC_ROWS][ZN_SPEC_COLS];
static zn_sonar_t g_zn_sonar[ZN_MAX_SONAR];
static uint32_t   g_zn_dist = 0;      /* Q8 vertical scrolling distance */
static uint32_t   g_zn_warp = 0;      /* Q8 music-reactive warp corridor phase */
static uint8_t    g_zn_sonar_cd = 0;
static uint8_t    g_zn_act_t = 0;     /* >0 while hero special action plays */
static uint8_t    g_zn_act_cd = 60;   /* ~1s initial trigger */
static uint8_t    g_zn_last_main = 0xFFu;

static inline uint32_t zn_hash(uint32_t n) {
    n = (n ^ 61u) ^ (n >> 16);
    n += (n << 3);
    n ^= (n >> 4);
    n *= 0x27D4EB2Du;
    return n ^ (n >> 15);
}

static inline int zn_wrap(int v, int m) {
    int r = v % m;
    return (r < 0) ? (r + m) : r;
}

static inline int zn_clamp(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static uint8_t zn_band_avg(const viz_frame_t *f, const viz_scene_ctx_t *ctx, int lo, int hi) {
    uint32_t sum = 0;
    int cnt = hi - lo + 1;
    for (int i = lo; i <= hi; i++) sum += apply_gain(f->bands[i], ctx->master_gain);
    return (uint8_t)(sum / (uint32_t)cnt);
}

/* Rotate local (lx, ly) around (cx, cy) by Q10 angle a10 (0..1023) */
static void zn_rot_line(uint16_t *fb, int cx, int cy, int lx0, int ly0, int lx1, int ly1,
                        uint16_t a10, uint16_t col, bool add) {
    int32_t cs = gfx_cos10(a10);
    int32_t sn = gfx_sin10(a10);
    int x0 = cx + (int)((lx0 * cs - ly0 * sn) >> 12);
    int y0 = cy + (int)((lx0 * sn + ly0 * cs) >> 12);
    int x1 = cx + (int)((lx1 * cs - ly1 * sn) >> 12);
    int y1 = cy + (int)((lx1 * sn + ly1 * cs) >> 12);
    gfx_draw_line(fb, x0, y0, x1, y1, col, add);
}

static void zn_draw_star(uint16_t *fb, int cx, int cy, int r, uint16_t col) {
    gfx_hline(fb, cx - r, cx + r, cy, col);
    gfx_vline(fb, cx, cy - r, cy + r, col);
    int d = (r * 7) / 10;
    if (d > 0) {
        gfx_draw_line(fb, cx - d, cy - d, cx + d, cy + d, col, true);
        gfx_draw_line(fb, cx - d, cy + d, cx + d, cy - d, col, true);
    }
}

static void scene_zenith_init(void) {
    memset(g_zn_spec, 0, sizeof(g_zn_spec));
    memset(g_zn_sonar, 0, sizeof(g_zn_sonar));
    g_zn_dist = 0;
    g_zn_warp = 0;
    g_zn_sonar_cd = 0;
    g_zn_act_t = 0;
    g_zn_act_cd = 60;
    g_zn_last_main = 0xFFu;
}

/* Shared 12 phosphor colors + 16 cohesive themes matching Horizon World */
typedef struct {
    uint16_t bd_top;
    uint16_t bd_bot;
    uint8_t  c_main;
    uint8_t  c_bg;
    uint8_t  c_tropo;
    uint8_t  c_viz;
    uint8_t  c_ground;
} zn_theme_t;

static uint16_t zn_phosphor_rgb565(uint8_t idx) {
    static const uint16_t k_pal[12] = {
        0xA79Au, /* 0: Mint phosphor */
        0x8659u, /* 1: Ice blue */
        0xFB32u, /* 2: Hot pink */
        0xF64Fu, /* 3: Amber terminal */
        0xB51Du, /* 4: Violet haze */
        0xE73Bu, /* 5: Paper white */
        0xF9EFu, /* 6: Neon coral */
        0x079Fu, /* 7: Electric cyan */
        0xCFE5u, /* 8: Acid lime */
        0xFC45u, /* 9: Tangerine flare */
        0xFEC7u, /* 10: Solar yellow */
        0xDB3Fu  /* 11: Hyper magenta */
    };
    return k_pal[idx % 12u];
}

static const zn_theme_t *zn_get_theme(uint8_t k8) {
    static const zn_theme_t k_themes[16] = {
        { 0x0000u, 0x0000u,  0,  3,  1,  5,  2 }, /* 0: Phosphor classic */
        { 0x0842u, 0x0842u,  2,  4,  1,  0,  3 }, /* 1: Midnight neon */
        { 0x1168u, 0x0842u,  1,  5,  0,  1,  3 }, /* 2: Blue hour */
        { 0x30A4u, 0x1883u,  3,  2,  4,  5,  3 }, /* 3: Afterglow */
        { 0x20E7u, 0x08A3u,  2,  1,  4,  3,  2 }, /* 4: Arcade dusk */
        { 0x0185u, 0x10E5u,  0,  1,  0,  5,  4 }, /* 5: Aurora */
        { 0x0905u, 0x0905u,  0,  5,  1,  0,  3 }, /* 6: Deep teal */
        { 0x0000u, 0x0000u,  5,  5,  1,  5,  5 }, /* 7: Paper CRT */
        { 0x2847u, 0x10C6u,  6,  7, 11, 10,  9 }, /* 8: Miami Vice */
        { 0x0167u, 0x08E5u,  8,  6,  7, 10,  9 }, /* 9: Tropical Neon */
        { 0x2046u, 0x10A5u,  8, 11,  7,  6, 10 }, /* 10: Acid Candy */
        { 0x2844u, 0x1063u, 10,  9,  6,  7, 11 }, /* 11: Synthwave Gold */
        { 0x1087u, 0x08A4u,  7, 10,  6,  8, 11 }, /* 12: Prism Pop */
        { 0x0923u, 0x08A3u,  8, 10,  9,  7,  6 }, /* 13: Cyber Citrus */
        { 0x1827u, 0x0844u, 11,  7,  6,  8, 10 }, /* 14: Ultraviolet */
        { 0x0968u, 0x18C6u,  9,  6,  7,  8, 10 }, /* 15: Coral Reef */
    };
    return &k_themes[(k8 >> 4) & 15u];
}

static void zn_draw_backdrop(uint16_t *fb, const zn_theme_t *th) {
    if (th->bd_top == th->bd_bot) {
        gfx_clear(fb, th->bd_top);
        return;
    }
    for (int y = 0; y < VIZ_DISP_HEIGHT; y++) {
        uint8_t t = (uint8_t)((y * 255) / (VIZ_DISP_HEIGHT - 1));
        gfx_hline(fb, 0, VIZ_DISP_WIDTH - 1, y, rgb565_lerp(th->bd_top, th->bd_bot, t));
    }
}

/* ============================================================================
 * LAYER 1 (Bottom): GROUND (K4: 1..8)
 * 1=Cityscape, 2=Mountains/Rivers, 3=Trees, 4=Giant Spaceship,
 * 5=Army Vehicles, 6=Wavy Ocean, 7=Trippy Zig-Zags, 8=Matrix Text
 * ============================================================================ */
static void zn_draw_ground(uint16_t *fb, uint8_t opt, uint32_t dist_px, uint32_t frame,
                           uint8_t e_gnd, uint16_t col) {
    if (opt == 0u) return;
    /* Keep Ground bright & clearly legible on 240x240 TFT (K7 modulates Troposphere, matching BBS) */
    uint16_t c_hi  = col;
    uint16_t c_mid = rgb565_scale(col, 215u);
    uint16_t c_lo  = rgb565_scale(col, 155u);
    int scroll = (int)(dist_px >> 1); /* Ground parallax = 0.5x */

    if (opt == 1u) {
        /* 1. Cityscape: non-uniform urban blocks, stepped skyscrapers, courtyards, plazas (no 'H') */
        static const int k_col_x[5] = { 0, 46, 102, 148, 198 };
        static const int k_col_w[5] = { 46, 56, 46, 50, 42 };
        static const int k_row_h[5] = { 44, 58, 48, 54, 46 };
        for (int c = 0; c < 5; c++) {
            int cx0 = k_col_x[c];
            int cw  = k_col_w[c];
            int rh  = k_row_h[c];
            int cscroll = scroll + c * 17;
            int off = zn_wrap(cscroll, rh);
            int base_row = cscroll / rh;
            gfx_vline(fb, cx0, 0, VIZ_DISP_HEIGHT - 1, rgb565_scale(c_lo, 145u));
            for (int r = -1; r < 7; r++) {
                int wy = r * rh + off - rh;
                int id_row = base_row - r;
                uint32_t h = zn_hash((uint32_t)(id_row * 37 + c * 23 + 11));
                gfx_hline(fb, cx0, cx0 + cw - 1, wy, rgb565_scale(c_lo, 145u));
                int bx = cx0 + 3 + (int)(h & 3u);
                int by = wy + 3 + (int)((h >> 2) & 3u);
                int bw = cw - 7 - (int)((h >> 4) & 3u);
                int bh = rh - 7 - (int)((h >> 6) & 3u);
                if (bw < 14 || bh < 14) continue;
                int kind = (int)((h >> 8) % 5u);
                if (kind == 0) {
                    /* Stepped skyscraper with offset penthouse & mast */
                    gfx_draw_rect(fb, bx, by, bw, bh, c_mid);
                    gfx_draw_rect(fb, bx + 5, by + 4, bw - 12, bh - 10, c_hi);
                    gfx_fill_rect(fb, bx + 9, by + 8, 5, 5, (e_gnd > 95u) ? c_hi : c_lo);
                } else if (kind == 1) {
                    /* L-shaped block around open courtyard */
                    int cw2 = bw / 2, ch2 = bh / 2;
                    gfx_hline(fb, bx, bx + bw, by, c_mid);
                    gfx_vline(fb, bx, by, by + bh, c_mid);
                    gfx_hline(fb, bx, bx + cw2, by + bh, c_mid);
                    gfx_vline(fb, bx + cw2, by + ch2, by + bh, c_mid);
                    gfx_hline(fb, bx + cw2, bx + bw, by + ch2, c_mid);
                    gfx_vline(fb, bx + bw, by, by + ch2, c_mid);
                    gfx_draw_circle(fb, bx + cw2 + (bw - cw2) / 2, by + ch2 + (bh - ch2) / 2, 4, c_hi, false);
                } else if (kind == 2) {
                    /* Cluster of 3 mismatched small urban buildings */
                    int sx = bw / 2, sy = bh / 2;
                    gfx_draw_rect(fb, bx, by, sx - 2, sy + 2, c_hi);
                    gfx_draw_rect(fb, bx + sx + 1, by + 2, bw - sx - 1, bh - 4, c_mid);
                    gfx_draw_rect(fb, bx + 1, by + sy + 4, sx - 3, bh - sy - 4, c_lo);
                } else if (kind == 3) {
                    /* Industrial warehouse + storage silos */
                    int ww = (bw * 2) / 3;
                    gfx_draw_rect(fb, bx, by, ww, bh, c_mid);
                    gfx_draw_line(fb, bx + 2, by + bh / 3, bx + ww - 2, by + bh / 3 - 3, c_lo, false);
                    gfx_draw_line(fb, bx + 2, by + (bh * 2) / 3, bx + ww - 2, by + (bh * 2) / 3 - 3, c_lo, false);
                    gfx_draw_circle(fb, bx + ww + (bw - ww) / 2, by + bh / 3, 4, c_hi, false);
                    gfx_draw_circle(fb, bx + ww + (bw - ww) / 2, by + (bh * 2) / 3, 4, c_mid, false);
                } else {
                    /* Urban park / plaza with diagonal paths & fountain */
                    gfx_draw_line(fb, bx, by, bx + bw, by + bh, c_lo, false);
                    gfx_draw_line(fb, bx + bw, by, bx, by + bh, c_lo, false);
                    gfx_draw_circle(fb, bx + bw / 2, by + bh / 2, 6 + (e_gnd >> 7), c_hi, false);
                }
            }
        }
    } else if (opt == 2u) {
        /* 2. Mountains / Rivers / Lakes: winding river + topo mountain peaks + lakes */
        int prev_rx = 120 + ((gfx_sin10((uint16_t)(((-scroll) * 3) & 1023)) * 52) >> 12);
        for (int y = 0; y < VIZ_DISP_HEIGHT; y += 4) {
            uint16_t a = (uint16_t)(((y - scroll) * 3) & 1023);
            uint16_t a2 = (uint16_t)(((y - scroll) * 7) & 1023);
            int rx = 120 + ((gfx_sin10(a) * 46 + gfx_cos10(a2) * 14) >> 12);
            int rw = 11 + ((gfx_sin10((uint16_t)((a * 2) & 1023)) * 4) >> 12);
            gfx_draw_line(fb, prev_rx - rw, y - 4, rx - rw, y, c_hi, false);
            gfx_draw_line(fb, prev_rx + rw, y - 4, rx + rw, y, c_hi, false);
            if ((y & 8) == 0) {
                gfx_hline(fb, rx - rw + 3, rx + rw - 3, y, c_lo);
            }
            prev_rx = rx;
        }
        /* Topographic mountain peaks & oval lakes flanking the river */
        int tile = 72;
        int off = zn_wrap(scroll, tile);
        int base_r = scroll / tile;
        for (int r = -1; r < 5; r++) {
            int wy = r * tile + off - tile;
            int id = base_r - r;
            for (int side = 0; side < 2; side++) {
                uint32_t h = zn_hash((uint32_t)(id * 53 + side * 19 + 11));
                int px = (side == 0) ? (22 + (int)(h % 44u)) : (174 + (int)(h % 44u));
                int py = wy + 20 + (int)((h >> 6) % 32u);
                if ((h & 3u) == 0u) {
                    /* Lake contour */
                    gfx_draw_circle(fb, px, py, 16, c_mid, false);
                    gfx_draw_circle(fb, px + 4, py + 2, 10, c_lo, false);
                    gfx_hline(fb, px - 6, px + 6, py, c_hi);
                } else {
                    /* Concentric topographic mountain peak */
                    int rad = 22 + (int)((h >> 8) & 7u) + (e_gnd >> 6);
                    gfx_draw_circle(fb, px, py, rad, c_lo, false);
                    gfx_draw_circle(fb, px + 2, py - 2, (rad * 2) / 3, c_mid, false);
                    gfx_draw_diamond(fb, px + 3, py - 3, rad / 3, rad / 3, c_hi, false);
                }
            }
        }
    } else if (opt == 3u) {
        /* 3. Trees: top-down broadleaf scalloped crowns + radial-bough pine trees */
        int tile = 46;
        int off = zn_wrap(scroll, tile);
        int base_r = scroll / tile;
        int sway = (gfx_sin10((uint16_t)((frame * 8u) & 1023u)) * 2) >> 12;
        for (int r = -1; r < 7; r++) {
            int wy = r * tile + off - tile;
            int id = base_r - r;
            for (int c = 0; c < 6; c++) {
                uint32_t h = zn_hash((uint32_t)(id * 41 + c * 23 + 3));
                if ((h % 6u) == 0u) continue; /* natural clearing */
                int tx = c * 42 + 6 + (int)(h % 24u) + sway;
                int ty = wy + (int)((h >> 5) % 26u);
                int tr = 11 + (int)((h >> 10) & 7u);
                if ((h & 0x4000u) != 0u) {
                    /* Top-down Pine / Evergreen: 8 radial jagged bough sprays + center apex */
                    for (int b = 0; b < 8; b++) {
                        uint16_t a = (uint16_t)((b * 128u + (h & 63u)) & 1023u);
                        int len = tr + ((b & 1) ? -2 : 2);
                        int ex = tx + ((gfx_cos10(a) * len) >> 12);
                        int ey = ty + ((gfx_sin10(a) * len) >> 12);
                        gfx_draw_line(fb, tx, ty, ex, ey, (b & 1) ? c_mid : c_hi, false);
                        /* Little side needle V-twigs */
                        int mx = tx + ((gfx_cos10(a) * (len * 2 / 3)) >> 12);
                        int my = ty + ((gfx_sin10(a) * (len * 2 / 3)) >> 12);
                        uint16_t ap = (uint16_t)((a + 190u) & 1023u);
                        gfx_draw_line(fb, mx, my, mx + ((gfx_cos10(ap) * 4) >> 12), my + ((gfx_sin10(ap) * 4) >> 12), c_lo, false);
                    }
                    gfx_fill_circle(fb, tx, ty, 2 + (e_gnd >> 7), c_hi);
                } else {
                    /* Top-down Broadleaf Oak: scalloped 5-lobe foliage rosette + inner branches */
                    for (int l = 0; l < 5; l++) {
                        uint16_t a = (uint16_t)((l * 204u + (h & 127u)) & 1023u);
                        int lx = tx + ((gfx_cos10(a) * (tr / 2)) >> 12);
                        int ly = ty + ((gfx_sin10(a) * (tr / 2)) >> 12);
                        gfx_draw_circle(fb, lx, ly, (tr * 3) / 5, (l < 2) ? c_hi : c_mid, false);
                    }
                    /* Subtle interior branching limbs */
                    for (int b = 0; b < 3; b++) {
                        uint16_t a = (uint16_t)((b * 341u + (h & 95u)) & 1023u);
                        gfx_draw_line(fb, tx, ty, tx + ((gfx_cos10(a) * (tr / 2)) >> 12),
                                      ty + ((gfx_sin10(a) * (tr / 2)) >> 12), c_lo, false);
                    }
                    gfx_draw_circle(fb, tx - 2, ty - 2, tr / 3, c_hi, false);
                }
            }
        }
    } else if (opt == 4u) {
        /* 4. Giant Spaceship: asymmetric, staggered megastructure dreadnought hull */
        int seg = 64;
        int off = zn_wrap(scroll, seg);
        int base_r = scroll / seg;
        for (int r = -1; r < 6; r++) {
            int wy = r * seg + off - seg;
            int id = base_r - r;
            uint32_t h  = zn_hash((uint32_t)(id * 67 + 19));
            uint32_t hn = zn_hash((uint32_t)((id - 1) * 67 + 19));
            int lx  = 8  + (int)(h  % 28u);
            int rx  = 232 - (int)((h  >> 6) % 28u);
            int lxn = 8  + (int)(hn % 28u);
            int rxn = 232 - (int)((hn >> 6) % 28u);
            int spine = 88 + (int)((h >> 12) % 64u); /* Shifting asymmetric spine! */
            /* Outer beveled armor flanks */
            gfx_vline(fb, lx, wy, wy + seg - 14, c_hi);
            gfx_draw_line(fb, lx, wy + seg - 14, lxn, wy + seg, c_hi, false);
            gfx_vline(fb, rx, wy, wy + seg - 14, c_hi);
            gfx_draw_line(fb, rx, wy + seg - 14, rxn, wy + seg, c_hi, false);
            /* Staggered bulkhead seam + spine trench */
            gfx_draw_line(fb, lx, wy, spine - 12, wy + 7, c_mid, false);
            gfx_hline(fb, spine - 12, spine + 12, wy + 7, c_mid);
            gfx_draw_line(fb, spine + 12, wy + 7, rx, wy, c_mid, false);
            gfx_vline(fb, spine - 9, wy, wy + seg, c_lo);
            gfx_vline(fb, spine + 9, wy, wy + seg, c_lo);

            /* Asymmetric left & right deck modules (4 distinct archetypes) */
            for (int side = 0; side < 2; side++) {
                int mx = (side == 0) ? (lx + 6) : (spine + 13);
                int mw = (side == 0) ? (spine - 13 - mx) : (rx - 6 - mx);
                if (mw < 26) continue;
                int mkind = (int)(((h >> (side ? 18 : 14)) + (uint32_t)side) % 4u);
                if (mkind == 0) {
                    /* Hangar bay with glowing runway strips */
                    gfx_draw_rect(fb, mx + 2, wy + 12, mw - 4, seg - 22, c_mid);
                    for (int d = 0; d < 3; d++) {
                        gfx_hline(fb, mx + mw / 3, mx + (mw * 2) / 3, wy + 20 + d * 12, c_hi);
                    }
                } else if (mkind == 1) {
                    /* Tiered command bridge island + radar dish */
                    gfx_draw_rect(fb, mx + 4, wy + 14, (mw * 2) / 3, seg - 28, c_hi);
                    gfx_draw_rect(fb, mx + 9, wy + 20, mw / 3, seg - 40, c_mid);
                    gfx_draw_circle(fb, mx + mw - 10, wy + seg - 20, 6, c_hi, false);
                } else if (mkind == 2) {
                    /* Exposed reactor core pit + coolant pipes */
                    int rcx = mx + mw / 2, rcy = wy + seg / 2;
                    int rr = 8 + (e_gnd >> 6);
                    gfx_draw_line(fb, mx + 2, wy + 14, rcx - rr, rcy - 4, c_lo, false);
                    gfx_draw_line(fb, mx + mw - 2, wy + seg - 14, rcx + rr, rcy + 4, c_lo, false);
                    gfx_draw_circle(fb, rcx, rcy, rr, c_hi, true);
                    gfx_fill_circle(fb, rcx, rcy, 3, c_hi);
                } else {
                    /* Radiator cooling fins + defense turret */
                    for (int f = 0; f < 4; f++) {
                        gfx_hline(fb, mx + 3, mx + mw / 2, wy + 16 + f * 9, c_mid);
                    }
                    int tx = mx + (mw * 3) / 4, ty = wy + seg / 2;
                    gfx_draw_circle(fb, tx, ty, 6, c_mid, false);
                    uint16_t ta = (uint16_t)(((frame * 5u) + h + (uint32_t)side * 200u) & 1023u);
                    zn_rot_line(fb, tx, ty, -2, 0, -2, -13, ta, c_hi, false);
                    zn_rot_line(fb, tx, ty,  2, 0,  2, -13, ta, c_hi, false);
                }
            }
        }
    } else if (opt == 5u) {
        /* 5. Army Vehicles: tanks with rotating turrets & APCs slowly creeping */
        /* Subtle tactical ground grid */
        int grid = 40;
        int goff = zn_wrap(scroll, grid);
        for (int gx = 20; gx < VIZ_DISP_WIDTH; gx += grid) {
            gfx_vline(fb, gx, 0, VIZ_DISP_HEIGHT - 1, rgb565_scale(c_lo, 90));
        }
        for (int gy = goff - grid; gy < VIZ_DISP_HEIGHT; gy += grid) {
            gfx_hline(fb, 0, VIZ_DISP_WIDTH - 1, gy, rgb565_scale(c_lo, 90));
        }
        /* Convoy of 7 slow tanks & armored vehicles */
        int vscroll = (int)((dist_px * 3u) >> 3); /* Slower than ground so they visibly creep */
        for (int i = 0; i < 7; i++) {
            uint32_t h = zn_hash((uint32_t)(i * 97 + 13));
            int vx = 28 + (i * 31 + (int)(h % 14u)) % 184;
            int vy = zn_wrap((int)(h % 280u) + vscroll + ((i & 1) ? (int)(frame >> 2) : -(int)(frame >> 3)), 280) - 20;
            if ((i % 3) != 2) {
                /* Tank: treads + hull + slowly swiveling turret & cannon */
                gfx_fill_rect(fb, vx - 10, vy - 13, 4, 26, c_lo);
                gfx_fill_rect(fb, vx + 6,  vy - 13, 4, 26, c_lo);
                gfx_draw_rect(fb, vx - 7,  vy - 11, 14, 22, c_mid);
                gfx_draw_circle(fb, vx, vy, 5, c_hi, false);
                uint16_t ta = (uint16_t)(((gfx_sin10((uint16_t)((frame * 4u + i * 170u) & 1023u)) * 180) >> 12) & 1023u);
                zn_rot_line(fb, vx, vy, 0, 0, 0, -16, ta, c_hi, false);
            } else {
                /* Armored APC / truck */
                gfx_draw_rect(fb, vx - 6, vy - 12, 12, 24, c_mid);
                gfx_hline(fb, vx - 5, vx + 5, vy - 4, c_hi);
                gfx_draw_rect(fb, vx - 4, vy + 1, 8, 8, c_lo);
                /* Wheels */
                gfx_vline(fb, vx - 7, vy - 9, vy - 5, c_hi);
                gfx_vline(fb, vx + 7, vy - 9, vy - 5, c_hi);
                gfx_vline(fb, vx - 7, vy + 5, vy + 9, c_hi);
                gfx_vline(fb, vx + 7, vy + 5, vy + 9, c_hi);
            }
        }
    } else if (opt == 6u) {
        /* 6. Wavy Ocean: scrolling undulating sine wave crests + sea foam sparkles */
        int spacing = 18;
        int off = zn_wrap(scroll, spacing);
        int amp = 5 + (e_gnd >> 6);
        for (int row = -1; row < 15; row++) {
            int base_y = row * spacing + off;
            uint16_t col_w = (row & 1) ? c_mid : c_lo;
            int px = 0;
            int py = base_y + ((gfx_sin10((uint16_t)(((row * 140) + (int)(frame * 6u)) & 1023u)) * amp) >> 12);
            for (int x = 12; x <= VIZ_DISP_WIDTH; x += 12) {
                uint16_t a = (uint16_t)((x * 11 + row * 140 + (int)(frame * 6u)) & 1023u);
                int ny = base_y + ((gfx_sin10(a) * amp) >> 12);
                gfx_draw_line(fb, px, py, x, ny, col_w, false);
                if (((x + row * 12) % 60 == 0) && ((frame + (uint32_t)row) & 4u)) {
                    gfx_hline(fb, x - 3, x + 3, ny - 1, c_hi);
                }
                px = x;
                py = ny;
            }
        }
    } else if (opt == 7u) {
        /* 7. Trippy Zig-Zags: seamlessly scrolling world-space 90-degree ribbons + echoes */
        int step_u = 24;
        int k_top = (scroll / step_u) + 3;
        int k_bot = ((scroll - VIZ_DISP_HEIGHT) / step_u) - 2;
        int echo = 4 + (e_gnd >> 6);
        int amp_boost = 256 + (int)(e_gnd >> 2); /* 1.0x .. 1.25x audio width breath */
        for (int b = 0; b < 5; b++) {
            int base_x = 24 + b * 48;
            int prev_x = 0, prev_y = 0;
            bool has_prev = false;
            for (int k = k_top; k >= k_bot; k--) {
                uint32_t uk = (uint32_t)k;
                uint32_t h1 = zn_hash((uint32_t)b * 53u + uk * 19u + 7u);
                uint32_t h2 = zn_hash((uint32_t)b * 29u + uk * 67u + 13u);
                /* Pure world-space vertex coords: continuous scrolling with zero snapping */
                int y = scroll - (k * step_u + (int)(h1 % 14u));
                int side = ((k & 1) ? 1 : -1) * (((h2 & 7u) == 0u) ? -1 : 1);
                int mag = (8 + (int)((h2 >> 3) % 24u));
                int x = base_x + (side * mag * amp_boost) / 256;
                if (has_prev) {
                    /* 90-degree vertical run from prev_y down to y at prev_x */
                    int y_lo = (prev_y < y) ? prev_y : y;
                    int y_hi = (prev_y < y) ? y : prev_y;
                    gfx_vline(fb, prev_x, y_lo, y_hi, c_hi);
                    gfx_vline(fb, prev_x + echo, y_lo + echo, y_hi + echo, c_mid);
                    gfx_vline(fb, prev_x - echo, y_lo - echo, y_hi - echo, c_lo);
                    /* 90-degree horizontal jag from prev_x to x at y */
                    int x_lo = (prev_x < x) ? prev_x : x;
                    int x_hi = (prev_x < x) ? x : prev_x;
                    gfx_hline(fb, x_lo, x_hi, y, c_hi);
                    gfx_hline(fb, x_lo + echo, x_hi + echo, y + echo, c_mid);
                    gfx_hline(fb, x_lo - echo, x_hi - echo, y - echo, c_lo);
                }
                if ((k & 3) == 0) gfx_fill_circle(fb, x, y, 2, c_hi);
                prev_x = x;
                prev_y = y;
                has_prev = true;
            }
        }
    } else {
        /* 8. Matrix Text: subtle/simple scrolling vertical columns of minimal glyphs */
        static const char k_glyphs[16] = {
            '0', '1', '2', '3', '4', '5', '6', '7',
            '8', '9', 'A', 'C', 'E', 'F', '+', ':'
        };
        for (int col_i = 0; col_i < 16; col_i++) {
            uint32_t h = zn_hash((uint32_t)(col_i * 73 + 29));
            int x = 6 + col_i * 15;
            int spd = 1 + (int)(h & 1u);
            int head_y = zn_wrap((int)(h % 260u) + scroll * spd, 280) - 20;
            int len = 5 + (int)((h >> 4) & 3u);
            for (int k = 0; k < len; k++) {
                int gy = head_y - k * 11;
                if (gy < -8 || gy >= VIZ_DISP_HEIGHT) continue;
                uint32_t gh = zn_hash((uint32_t)(col_i * 131 + (gy / 11) * 19 + (int)(frame >> 4)));
                char ch = k_glyphs[gh & 15u];
                uint16_t gc = (k == 0) ? c_hi : ((k < 3) ? c_mid : rgb565_scale(c_lo, 140));
                gfx_draw_char(fb, x, gy, ch, gc, 1);
            }
        }
    }
}

/* ============================================================================
 * LAYER 2: VERTICAL / TOP-DOWN AUDIO VISUALIZER (K5: 1..8)
 * 1=Dual Side Bars, 2=Vert Waveform, 3=Radar Sweep, 4=Topo Rings,
 * 5=Sonar Ripples, 6=Warp Corridor, 7=Spectrogram, 8=Energy Grid
 * ============================================================================ */
static void zn_draw_visualizer(uint16_t *fb, uint8_t opt, uint32_t dist_px,
                               const viz_frame_t *f, const viz_scene_ctx_t *ctx,
                               uint16_t col, uint16_t dim) {
    if (opt == 0u) return;

    if (opt == 1u) {
        /* 1. Dual Side Bars: symmetric FFT bars hugging left and right edges */
        for (int i = 0; i < 16; i++) {
            uint8_t v = apply_gain(f->bands[i], ctx->master_gain);
            int len = 4 + ((int)v * 58) / 255;
            int y = 12 + i * 14;
            gfx_fill_rect(fb, 2, y, len, 8, dim);
            gfx_draw_rect(fb, 2, y, len, 8, col);
            gfx_fill_rect(fb, VIZ_DISP_WIDTH - 2 - len, y, len, 8, dim);
            gfx_draw_rect(fb, VIZ_DISP_WIDTH - 2 - len, y, len, 8, col);
        }
    } else if (opt == 2u) {
        /* 2. Vert Waveform: vertical oscilloscope ribbon running down center */
        gfx_vline(fb, 120, 4, 236, rgb565_scale(dim, 70));
        int px = 120, py = 0;
        for (int i = 0; i <= 48; i++) {
            int y = (i * 239) / 48;
            uint8_t b0 = apply_gain(f->bands[i & 15], ctx->master_gain);
            uint8_t b1 = apply_gain(f->bands[(i + 5) & 15], ctx->master_gain);
            uint16_t a = (uint16_t)((i * 44u + ctx->frame_num * 18u) & 1023u);
            int amp = 10 + (((int)b0 + (int)b1) >> 2);
            int dx = (gfx_sin10(a) * amp) >> 12;
            int x = zn_clamp(120 + dx, 14, VIZ_DISP_WIDTH - 14);
            if (i > 0) {
                gfx_draw_line(fb, px, py, x, y, col, true);
                gfx_draw_line(fb, 240 - px, py, 240 - x, y, dim, false);
            }
            px = x;
            py = y;
        }
    } else if (opt == 3u) {
        /* 3. Radar Sweep: concentric rings + crosshairs + rotating sweep arm & blips */
        int cx = 120, cy = 120;
        for (int r = 28; r <= 112; r += 28) {
            gfx_draw_circle(fb, cx, cy, r, dim, false);
        }
        gfx_hline(fb, 8, 232, cy, dim);
        gfx_vline(fb, cx, 8, 232, dim);
        uint16_t sweep = (uint16_t)((ctx->frame_num * 9u) & 1023u);
        for (int trail = 0; trail < 3; trail++) {
            uint16_t a = (uint16_t)((sweep - (uint16_t)(trail * 18u)) & 1023u);
            uint16_t sc = (trail == 0) ? col : rgb565_scale(col, (uint8_t)(160 - trail * 50));
            gfx_draw_line(fb, cx, cy, cx + ((gfx_cos10(a) * 112) >> 12),
                          cy + ((gfx_sin10(a) * 112) >> 12), sc, true);
        }
        /* Audio-reactive blips along the bands */
        for (int i = 0; i < 8; i++) {
            uint8_t v = apply_gain(f->bands[i * 2], ctx->master_gain);
            if (v > 65u) {
                uint16_t ba = (uint16_t)((i * 128u + 40u) & 1023u);
                int br = 20 + ((int)v * 86) / 255;
                int bx = cx + ((gfx_cos10(ba) * br) >> 12);
                int by = cy + ((gfx_sin10(ba) * br) >> 12);
                gfx_fill_circle(fb, bx, by, 2 + (v >> 7), col);
            }
        }
    } else if (opt == 4u) {
        /* 4. Topo Rings: concentric audio-warped topographic contour rings */
        int cx = 120, cy = 120;
        for (int ring = 0; ring < 5; ring++) {
            int base_r = 22 + ring * 21;
            uint16_t rc = (ring & 1) ? dim : col;
            int px = 0, py = 0;
            for (int seg = 0; seg <= 24; seg++) {
                uint16_t a = (uint16_t)((seg * 1024 / 24) & 1023u);
                uint8_t b = apply_gain(f->bands[(seg + ring * 2) & 15], ctx->master_gain);
                int r = base_r + ((int)b >> 4) + ((gfx_sin10((uint16_t)((a * 3u + ctx->frame_num * 6u) & 1023u)) * 5) >> 12);
                int x = cx + ((gfx_cos10(a) * r) >> 12);
                int y = cy + ((gfx_sin10(a) * r) >> 12);
                if (seg > 0) gfx_draw_line(fb, px, py, x, y, rc, ring == 2);
                px = x;
                py = y;
            }
        }
    } else if (opt == 5u) {
        /* 5. Sonar Ripples: expanding beat/energy rings from center */
        uint8_t bass = zn_band_avg(f, ctx, 0, 3);
        if (g_zn_sonar_cd > 0u) g_zn_sonar_cd--;
        if ((bass > 95u || f->beat_pulse > 130u) && g_zn_sonar_cd == 0u) {
            for (int i = 0; i < ZN_MAX_SONAR; i++) {
                if (g_zn_sonar[i].amp == 0u) {
                    g_zn_sonar[i].r = 8u;
                    g_zn_sonar[i].amp = (bass > 140u) ? 255u : 190u;
                    g_zn_sonar_cd = 10u;
                    break;
                }
            }
        }
        for (int i = 0; i < ZN_MAX_SONAR; i++) {
            if (g_zn_sonar[i].amp > 0u) {
                uint16_t rc = rgb565_scale(col, g_zn_sonar[i].amp);
                gfx_draw_circle(fb, 120, 120, g_zn_sonar[i].r, rc, true);
                g_zn_sonar[i].r = (uint8_t)(g_zn_sonar[i].r + 3u);
                g_zn_sonar[i].amp = (g_zn_sonar[i].amp > 6u) ? (uint8_t)(g_zn_sonar[i].amp - 6u) : 0u;
                if (g_zn_sonar[i].r > 132u) g_zn_sonar[i].amp = 0u;
            }
        }
        gfx_draw_circle(fb, 120, 120, 10 + (bass >> 5), col, false);
    } else if (opt == 6u) {
        /* 6. Warp Corridor: strongly music-reactive perspective tunnel surging on beats & 16 bands */
        int cx = 120, cy = 114;
        uint8_t bass = zn_band_avg(f, ctx, 0, 2);
        uint8_t mid  = zn_band_avg(f, ctx, 5, 9);
        uint8_t high = zn_band_avg(f, ctx, 11, 15);
        uint16_t wstep = (uint16_t)(48u + ((uint16_t)bass << 1) + ((uint16_t)f->beat_pulse * 3u));
        g_zn_warp += wstep;
        uint32_t wpx = g_zn_warp >> 8;

        /* Perspective corner rails brightening on beat hits */
        uint16_t rail_c = (f->beat_pulse > 120u) ? col : dim;
        gfx_draw_line(fb, cx, cy, 0, 0, rail_c, false);
        gfx_draw_line(fb, cx, cy, 239, 0, rail_c, false);
        gfx_draw_line(fb, cx, cy, 0, 239, rail_c, false);
        gfx_draw_line(fb, cx, cy, 239, 239, rail_c, false);

        /* 4-wall radial FFT equalizer bars shooting inward from edges */
        for (int i = 0; i < 16; i++) {
            uint8_t v = apply_gain(f->bands[i], ctx->master_gain);
            if (v < 24u) continue;
            int side = i >> 2;
            int pos = 30 + (i & 3) * 60;
            int ex = (side == 0 || side == 2) ? pos : ((side == 1) ? 239 : 0);
            int ey = (side == 1 || side == 3) ? pos : ((side == 2) ? 239 : 0);
            int reach = 32 + ((int)v * 180) / 255; /* 0..256 fraction toward center */
            int bx = ex + ((cx - ex) * reach) / 256;
            int by = ey + ((cy - ey) * reach) / 256;
            gfx_draw_line(fb, ex, ey, bx, by, (v > 120u) ? col : dim, v > 140u);
        }

        /* 8 audio-warping octagonal corridor frames surging outward */
        for (int i = 0; i < 8; i++) {
            int phase = zn_wrap((int)wpx + i * 30, 240);
            uint8_t b = apply_gain(f->bands[(i * 2) & 15], ctx->master_gain);
            int base_h = 8 + (phase * phase * 116) / (240 * 240);
            int half = base_h + ((base_h * ((int)b + (int)(f->beat_pulse >> 1))) >> 9);
            int bx = (half * (20 + (int)(mid >> 2))) >> 8;
            int by = (half * (20 + (int)(high >> 2))) >> 8;
            uint16_t rc = rgb565_scale(col, (uint8_t)zn_clamp(55 + (phase >> 1) + (b >> 1), 55, 255));
            bool glow = (b > 110u || f->beat_pulse > 130u);
            /* 8-point breathing corridor ring (corners + audio-bulged wall midpoints) */
            gfx_draw_line(fb, cx - half, cy - half, cx, cy - half - by, rc, glow);
            gfx_draw_line(fb, cx, cy - half - by, cx + half, cy - half, rc, glow);
            gfx_draw_line(fb, cx + half, cy - half, cx + half + bx, cy, rc, glow);
            gfx_draw_line(fb, cx + half + bx, cy, cx + half, cy + half, rc, glow);
            gfx_draw_line(fb, cx + half, cy + half, cx, cy + half + by, rc, glow);
            gfx_draw_line(fb, cx, cy + half + by, cx - half, cy + half, rc, glow);
            gfx_draw_line(fb, cx - half, cy + half, cx - half - bx, cy, rc, glow);
            gfx_draw_line(fb, cx - half - bx, cy, cx - half, cy - half, rc, glow);
        }
        /* Pulsing central warp core */
        int cr = 6 + (bass >> 4) + (f->beat_pulse >> 4);
        gfx_draw_diamond(fb, cx, cy, cr, cr, col, true);
    } else if (opt == 7u) {
        /* 7. Spectrogram: scrolling top-down 16x16 waterfall history */
        if ((ctx->frame_num & 1u) == 0u) {
            for (int r = ZN_SPEC_ROWS - 1; r > 0; r--) {
                memcpy(g_zn_spec[r], g_zn_spec[r - 1], ZN_SPEC_COLS);
            }
            for (int c = 0; c < ZN_SPEC_COLS; c++) {
                g_zn_spec[0][c] = apply_gain(f->bands[c], ctx->master_gain);
            }
        }
        for (int r = 0; r < ZN_SPEC_ROWS; r++) {
            int y = r * 15;
            for (int c = 0; c < ZN_SPEC_COLS; c++) {
                uint8_t v = g_zn_spec[r][c];
                if (v < 28u) continue;
                int x = c * 15 + 1;
                uint16_t sc = rgb565_scale(col, v);
                int h = 3 + ((int)v * 10) / 255;
                gfx_fill_rect(fb, x, y + (13 - h) / 2, 12, h, sc);
            }
        }
    } else {
        /* 8. Energy Grid: scrolling top-down square mesh warped by FFT bands */
        int cell = 24;
        int off = zn_wrap((int)dist_px, cell);
        for (int gx = 0; gx <= 10; gx++) {
            int x = gx * cell;
            uint8_t b = apply_gain(f->bands[(gx * 15) / 10], ctx->master_gain);
            int warp = ((int)b - 96) >> 4;
            gfx_draw_line(fb, x, 0, zn_clamp(x + warp, 0, 239), 120, dim, false);
            gfx_draw_line(fb, zn_clamp(x + warp, 0, 239), 120, x, 239, dim, false);
        }
        for (int gy = -1; gy <= 10; gy++) {
            int y = gy * cell + off;
            if (y < 0 || y >= VIZ_DISP_HEIGHT) continue;
            uint8_t b = apply_gain(f->bands[(gy + 2) & 15], ctx->master_gain);
            int dy = (int)b >> 5;
            gfx_hline(fb, 0, VIZ_DISP_WIDTH - 1, zn_clamp(y + dy, 0, 239), (b > 120u) ? col : dim);
        }
    }
}

/* ============================================================================
 * LAYER 3: BACKGROUND ENTITIES (K2: 1..8)
 * 1=Monsters, 2=Alien Invaders, 3=Birds, 4=Planes,
 * 5=Small UFOs, 6=Winged Sheep, 7=Flies, 8=Game of Life
 * ============================================================================ */

/* 3 classic 8x6 Alien Invader pixel-art sprites (2 animation frames each) */
static const uint8_t k_invaders[3][2][6] = {
    { { 0x24, 0x18, 0x3C, 0x66, 0xFF, 0x5A },
      { 0x24, 0x5A, 0xFF, 0x66, 0x3C, 0x42 } },
    { { 0x18, 0x3C, 0x7E, 0xDB, 0xFF, 0x42 },
      { 0x18, 0x3C, 0x7E, 0xDB, 0xFF, 0x24 } },
    { { 0x42, 0x3C, 0x66, 0xFF, 0x5A, 0x81 },
      { 0x42, 0xBD, 0xE7, 0x7E, 0x24, 0x42 } }
};

/* Conway's Game of Life multi-phase 5x4 bitmasks (Glider, LWSS, Blinker, Toad) */
static const uint8_t k_gol[4][2][4] = {
    { { 0x08, 0x04, 0x1C, 0x00 }, { 0x00, 0x14, 0x0C, 0x08 } }, /* Glider */
    { { 0x12, 0x10, 0x11, 0x0F }, { 0x1E, 0x11, 0x01, 0x12 } }, /* LWSS */
    { { 0x04, 0x04, 0x04, 0x00 }, { 0x00, 0x0E, 0x00, 0x00 } }, /* Blinker */
    { { 0x00, 0x0E, 0x1C, 0x00 }, { 0x04, 0x12, 0x12, 0x08 } }  /* Toad */
};

static void zn_draw_background(uint16_t *fb, uint8_t opt, uint32_t dist_px, uint32_t frame,
                               uint8_t e_bg, uint16_t col, uint16_t dim) {
    if (opt == 0u) return;
    int sc = (int)((dist_px * 3u) >> 2); /* Mid-altitude 0.75x parallax */
    int flap = (gfx_sin10((uint16_t)((frame * 34u) & 1023u)) * 5) >> 12;

    if (opt == 1u) {
        /* 1. Various Monsters: octopoids, horned beetles, winged beasts */
        for (int i = 0; i < 6; i++) {
            uint32_t h = zn_hash((uint32_t)(i * 83 + 5));
            int mx = 26 + (i * 38 + (int)(h % 18u)) % 188;
            int my = zn_wrap((int)(h % 270u) + sc, 270) - 15;
            int kind = i % 3;
            int wiggle = (gfx_sin10((uint16_t)((frame * 16u + i * 170u) & 1023u)) * 4) >> 12;
            if (kind == 0) {
                /* Tentacled octopoid */
                gfx_draw_circle(fb, mx, my, 8 + (e_bg >> 7), col, false);
                gfx_put_pixel(fb, mx - 3, my - 2, col);
                gfx_put_pixel(fb, mx + 3, my - 2, col);
                for (int t = -2; t <= 2; t++) {
                    gfx_draw_line(fb, mx + t * 3, my + 7, mx + t * 5 + wiggle, my + 16, dim, false);
                }
            } else if (kind == 1) {
                /* Horned beetle */
                gfx_draw_diamond(fb, mx, my, 7, 10, col, false);
                gfx_draw_line(fb, mx - 3, my - 9, mx - 7, my - 15, col, false);
                gfx_draw_line(fb, mx + 3, my - 9, mx + 7, my - 15, col, false);
                gfx_hline(fb, mx - 11, mx + 11, my - 2 + (wiggle >> 1), dim);
                gfx_hline(fb, mx - 11, mx + 11, my + 3 - (wiggle >> 1), dim);
            } else {
                /* Winged shadow beast */
                gfx_draw_circle(fb, mx, my, 5, col, false);
                gfx_draw_line(fb, mx - 4, my, mx - 15, my - 6 + flap, col, false);
                gfx_draw_line(fb, mx - 15, my - 6 + flap, mx - 10, my + 6, dim, false);
                gfx_draw_line(fb, mx + 4, my, mx + 15, my - 6 + flap, col, false);
                gfx_draw_line(fb, mx + 15, my - 6 + flap, mx + 10, my + 6, dim, false);
                gfx_draw_line(fb, mx, my + 5, mx + wiggle, my + 14, dim, false);
            }
        }
    } else if (opt == 2u) {
        /* 2. Alien Invaders: pixelated 8x6 2-frame arcade sprites */
        int anim = (int)((frame >> 4) & 1u);
        for (int i = 0; i < 8; i++) {
            uint32_t h = zn_hash((uint32_t)(i * 61 + 17));
            int sway = (gfx_sin10((uint16_t)((frame * 7u + i * 90u) & 1023u)) * 12) >> 12;
            int ix = zn_clamp(22 + (i % 4) * 56 + sway, 10, 212);
            int iy = zn_wrap((int)(h % 260u) + sc, 260) - 10;
            const uint8_t *spr = k_invaders[i % 3][anim];
            uint16_t ic = (i & 1) ? col : dim;
            for (int r = 0; r < 6; r++) {
                uint8_t bits = spr[r];
                for (int c = 0; c < 8; c++) {
                    if (bits & (0x80u >> c)) {
                        gfx_fill_rect(fb, ix + c * 2, iy + r * 2, 2, 2, ic);
                    }
                }
            }
        }
    } else if (opt == 3u) {
        /* 3. Various Birds: gulls, hawks, swallows flapping top-down */
        for (int i = 0; i < 9; i++) {
            uint32_t h = zn_hash((uint32_t)(i * 47 + 9));
            int bx = zn_wrap(20 + (int)(h % 200u) + ((i & 1) ? (int)(frame >> 2) : -(int)(frame >> 2)), 240);
            int by = zn_wrap((int)((h >> 6) % 260u) + sc, 260) - 10;
            int f_i = (gfx_sin10((uint16_t)((frame * 36u + i * 140u) & 1023u)) * 6) >> 12;
            int span = 8 + (i % 3) * 4;
            gfx_draw_line(fb, bx, by - 4, bx, by + 5, col, false);
            gfx_draw_line(fb, bx, by - 1, bx - span / 2, by - 3 + f_i / 2, col, false);
            gfx_draw_line(fb, bx - span / 2, by - 3 + f_i / 2, bx - span, by + 2 + f_i, dim, false);
            gfx_draw_line(fb, bx, by - 1, bx + span / 2, by - 3 + f_i / 2, col, false);
            gfx_draw_line(fb, bx + span / 2, by - 3 + f_i / 2, bx + span, by + 2 + f_i, dim, false);
        }
    } else if (opt == 4u) {
        /* 4. Various Planes: delta jets, biplanes, twin-props */
        for (int i = 0; i < 6; i++) {
            uint32_t h = zn_hash((uint32_t)(i * 71 + 21));
            int px = 26 + (i * 41 + (int)(h % 16u)) % 188;
            int py = zn_wrap((int)(h % 280u) + (int)((dist_px * 5u) >> 2), 280) - 20;
            int kind = i % 3;
            /* Subtle contrails */
            gfx_vline(fb, px - 4, py + 8, py + 22, rgb565_scale(dim, 110));
            gfx_vline(fb, px + 4, py + 8, py + 22, rgb565_scale(dim, 110));
            if (kind == 0) {
                /* Delta jet */
                gfx_vline(fb, px, py - 10, py + 8, col);
                gfx_draw_line(fb, px, py - 8, px - 10, py + 6, col, false);
                gfx_draw_line(fb, px, py - 8, px + 10, py + 6, col, false);
                gfx_hline(fb, px - 10, px + 10, py + 6, dim);
            } else if (kind == 1) {
                /* Biplane */
                gfx_vline(fb, px, py - 9, py + 9, col);
                gfx_hline(fb, px - 11, px + 11, py - 2, col);
                gfx_hline(fb, px - 10, px + 10, py + 1, dim);
                gfx_hline(fb, px - 4, px + 4, py + 8, dim);
            } else {
                /* Twin-prop */
                gfx_vline(fb, px, py - 9, py + 9, col);
                gfx_hline(fb, px - 12, px + 12, py - 1, col);
                gfx_vline(fb, px - 6, py - 5, py + 2, dim);
                gfx_vline(fb, px + 6, py - 5, py + 2, dim);
                gfx_hline(fb, px - 5, px + 5, py + 8, dim);
            }
        }
    } else if (opt == 5u) {
        /* 5. Small UFOs: weaving mini saucers with blinking rim pips */
        for (int i = 0; i < 7; i++) {
            uint32_t h = zn_hash((uint32_t)(i * 59 + 33));
            int sway = (gfx_sin10((uint16_t)((frame * 12u + i * 145u) & 1023u)) * 18) >> 12;
            int ux = zn_clamp(30 + (i * 31) % 180 + sway, 14, 226);
            int uy = zn_wrap((int)(h % 260u) + sc, 260) - 10;
            gfx_draw_circle(fb, ux, uy, 8, col, false);
            gfx_draw_circle(fb, ux, uy, 3, dim, false);
            for (int p = 0; p < 4; p++) {
                uint16_t a = (uint16_t)((p * 256u + frame * 18u + i * 64u) & 1023u);
                int lx = ux + ((gfx_cos10(a) * 6) >> 12);
                int ly = uy + ((gfx_sin10(a) * 6) >> 12);
                gfx_put_pixel(fb, lx, ly, col);
            }
        }
    } else if (opt == 6u) {
        /* 6. Winged Sheep: lots of fluffy winged sheep pointing DOWN */
        for (int i = 0; i < 10; i++) {
            uint32_t h = zn_hash((uint32_t)(i * 89 + 41));
            int sx = zn_wrap(18 + (int)(h % 204u) + ((gfx_sin10((uint16_t)((frame * 6u + i * 95u) & 1023u)) * 10) >> 12), 240);
            int sy = zn_wrap((int)((h >> 5) % 264u) + sc, 264) - 12;
            int wf = (gfx_sin10((uint16_t)((frame * 30u + i * 110u) & 1023u)) * 4) >> 12;
            /* Fluffy wool cloud body (tail puff at top, wool puffs down middle) */
            gfx_draw_circle(fb, sx, sy, 5, col, false);
            gfx_draw_circle(fb, sx - 3, sy - 2, 4, col, false);
            gfx_draw_circle(fb, sx + 3, sy - 2, 4, col, false);
            /* Cute head & floppy ears pointing DOWN */
            gfx_fill_circle(fb, sx, sy + 6, 2, dim);
            gfx_hline(fb, sx - 4, sx + 4, sy + 6, dim);
            /* Flapping angel wings swept upward/back */
            gfx_draw_line(fb, sx - 5, sy, sx - 13, sy - 5 - wf, col, false);
            gfx_draw_line(fb, sx - 13, sy - 5 - wf, sx - 9, sy + 2, dim, false);
            gfx_draw_line(fb, sx + 5, sy, sx + 13, sy - 5 - wf, col, false);
            gfx_draw_line(fb, sx + 13, sy - 5 - wf, sx + 9, sy + 2, dim, false);
        }
    } else if (opt == 7u) {
        /* 7. Flies: lots of buzzing flies darting erratically */
        for (int i = 0; i < 18; i++) {
            uint32_t h = zn_hash((uint32_t)(i * 37 + 101));
            int bx = 20 + (int)(h % 200u);
            int by = zn_wrap((int)((h >> 4) % 256u) + sc, 256) - 8;
            int jx = (gfx_sin10((uint16_t)((frame * 29u + i * 193u) & 1023u)) * 14) >> 12;
            int jy = (gfx_cos10((uint16_t)((frame * 41u + i * 137u) & 1023u)) * 10) >> 12;
            int fx = zn_clamp(bx + jx, 6, 233);
            int fy = zn_clamp(by + jy, 6, 233);
            int buzz = (int)(((frame + (uint32_t)i) & 1u) ? 3 : -2);
            gfx_fill_rect(fb, fx - 1, fy - 2, 3, 4, col);
            gfx_draw_line(fb, fx - 1, fy, fx - 5, fy + buzz, dim, false);
            gfx_draw_line(fb, fx + 1, fy, fx + 5, fy - buzz, dim, false);
        }
    } else {
        /* 8. Conway's Game of Life creatures (Gliders, LWSS, Blinkers, Toads) */
        int phase = (int)((frame >> 3) & 1u);
        for (int i = 0; i < 10; i++) {
            uint32_t h = zn_hash((uint32_t)(i * 113 + 7));
            int gx = 16 + (int)(h % 192u);
            int gy = zn_wrap((int)((h >> 6) % 264u) + sc, 264) - 12;
            int kind = i & 3;
            const uint8_t *pat = k_gol[kind][phase];
            uint16_t gc = (kind & 1) ? col : dim;
            for (int r = 0; r < 4; r++) {
                uint8_t row_bits = pat[r];
                for (int c = 0; c < 5; c++) {
                    if (row_bits & (0x10u >> c)) {
                        gfx_fill_rect(fb, gx + c * 4, gy + r * 4, 3, 3, gc);
                    }
                }
            }
        }
    }
}

/* ============================================================================
 * LAYER 4: TROPOSPHERE (K3: 1..8, equivalent to Landscape in Horizon World)
 * 1=Sparse Clouds, 2=Dense Clouds, 3=Bubbles, 4=Speed Streaks,
 * 5=Lasers, 6=Explosions, 7=Wind Gusts, 8=Flying Leaves
 * ============================================================================ */
static void zn_draw_troposphere(uint16_t *fb, uint8_t opt, uint32_t dist_px, uint32_t frame,
                                uint8_t e_tropo, uint8_t opacity, uint16_t col, uint16_t dim) {
    if (opt == 0u || opacity < 8u) return;
    uint16_t c_hi = rgb565_scale(col, opacity);
    uint16_t c_lo = rgb565_scale(dim, opacity);
    int sc = (int)dist_px;

    if (opt == 1u || opt == 2u) {
        /* 1. Sparse Clouds / 2. Dense Clouds */
        int count = (opt == 1u) ? 5 : 13;
        for (int i = 0; i < count; i++) {
            uint32_t h = zn_hash((uint32_t)(i * 107 + 23));
            int cx = 14 + (int)(h % 212u);
            int cy = zn_wrap((int)((h >> 5) % 280u) + sc + (i & 1) * (sc >> 2), 280) - 20;
            int r = (opt == 1u ? 14 : 18) + (int)((h >> 10) & 7u);
            gfx_draw_circle(fb, cx, cy, r, c_hi, false);
            gfx_draw_circle(fb, cx - r + 4, cy + 4, (r * 2) / 3, c_lo, false);
            gfx_draw_circle(fb, cx + r - 4, cy + 3, (r * 2) / 3, c_lo, false);
            if (opt == 2u) {
                gfx_draw_circle(fb, cx, cy - r / 2, (r * 3) / 4, c_lo, false);
            }
        }
    } else if (opt == 3u) {
        /* 3. Bubbles: translucent wobbling bubbles with specular highlight pips */
        for (int i = 0; i < 14; i++) {
            uint32_t h = zn_hash((uint32_t)(i * 79 + 11));
            int wob = (gfx_sin10((uint16_t)((frame * 11u + i * 97u) & 1023u)) * 10) >> 12;
            int bx = zn_clamp(16 + (int)(h % 208u) + wob, 8, 231);
            int by = zn_wrap((int)((h >> 4) % 268u) + sc + (i % 3) * (int)(frame >> 2), 268) - 14;
            int r = 5 + (int)((h >> 9) & 7u) + (e_tropo >> 7);
            gfx_draw_circle(fb, bx, by, r, (i & 1) ? c_hi : c_lo, false);
            gfx_put_pixel(fb, bx - r / 3, by - r / 3, c_hi);
            gfx_put_pixel(fb, bx - r / 3 + 1, by - r / 3, c_hi);
        }
    } else if (opt == 4u) {
        /* 4. Speed Streaks: vertical high-speed streaks zipping straight down */
        int fast = (int)(dist_px * 3u);
        for (int i = 0; i < 20; i++) {
            uint32_t h = zn_hash((uint32_t)(i * 43 + 71));
            int sx = 6 + (int)(h % 228u);
            int sy = zn_wrap((int)((h >> 4) % 290u) + fast + (i & 3) * 19, 290) - 35;
            int len = 18 + (int)((h >> 9) & 31u) + (e_tropo >> 4);
            gfx_vline(fb, sx, sy, sy + len, (i % 3 == 0) ? c_hi : c_lo);
        }
    } else if (opt == 5u) {
        /* 5. Lasers: beams coming from different directions with bright flares */
        for (int i = 0; i < 6; i++) {
            uint32_t cycle = (frame + (uint32_t)i * 23u) % 48u;
            uint32_t seed = (frame + (uint32_t)i * 23u) / 48u;
            if (cycle > 28u) continue;
            uint32_t h = zn_hash(seed * 131u + (uint32_t)i * 37u);
            uint16_t a = (uint16_t)(h & 1023u);
            int ox = 40 + (int)((h >> 10) % 160u);
            int oy = 40 + (int)((h >> 16) % 160u);
            int prog = (int)cycle * 11 - 120;
            int dx = (gfx_cos10(a) * 56) >> 12;
            int dy = (gfx_sin10(a) * 56) >> 12;
            int px = ox + ((gfx_cos10(a) * prog) >> 12);
            int py = oy + ((gfx_sin10(a) * prog) >> 12);
            gfx_draw_line(fb, px - dx, py - dy, px + dx, py + dy, c_hi, true);
            gfx_draw_circle(fb, px + dx, py + dy, 3, c_hi, true);
        }
    } else if (opt == 6u) {
        /* 6. Explosions: expanding top-down starburst rings + flying sparks */
        for (int i = 0; i < 5; i++) {
            uint32_t age = (frame + (uint32_t)i * 19u) % 52u;
            uint32_t seed = (frame + (uint32_t)i * 19u) / 52u;
            if (age > 34u) continue;
            uint32_t h = zn_hash(seed * 149u + (uint32_t)i * 53u);
            int ex = 26 + (int)(h % 188u);
            int ey = zn_wrap(26 + (int)((h >> 6) % 188u) + (int)age, 240);
            int r = 4 + (int)age + (e_tropo >> 6);
            uint8_t fade = (uint8_t)zn_clamp(255 - (int)age * 7, 24, 255);
            uint16_t ec = rgb565_scale(c_hi, fade);
            gfx_draw_circle(fb, ex, ey, r, ec, true);
            if (age < 14u) gfx_fill_circle(fb, ex, ey, (14 - (int)age) / 2, c_hi);
            for (int k = 0; k < 8; k++) {
                uint16_t a = (uint16_t)((k * 128u + (h & 63u)) & 1023u);
                int r0 = r / 2;
                int r1 = r + 5;
                gfx_draw_line(fb, ex + ((gfx_cos10(a) * r0) >> 12), ey + ((gfx_sin10(a) * r0) >> 12),
                                  ex + ((gfx_cos10(a) * r1) >> 12), ey + ((gfx_sin10(a) * r1) >> 12), ec, true);
            }
        }
    } else if (opt == 7u) {
        /* 7. Wind Gusts: sweeping curved wind ribbons with spiral curl tips */
        for (int i = 0; i < 7; i++) {
            uint32_t h = zn_hash((uint32_t)(i * 67 + 19));
            int wy = zn_wrap((int)(h % 250u) + sc, 250) - 5;
            int wx = zn_wrap((int)((h >> 6) % 280u) + (int)(frame * 3u) + i * 33, 280) - 40;
            int len = 46 + (int)((h >> 11) & 23u);
            int px = wx, py = wy;
            for (int s = 1; s <= 6; s++) {
                int nx = wx + (len * s) / 6;
                int ny = wy + ((gfx_sin10((uint16_t)((s * 140 + (int)(frame * 10u) + i * 90) & 1023u)) * 6) >> 12);
                gfx_draw_line(fb, px, py, nx, ny, (s >= 4) ? c_hi : c_lo, false);
                px = nx;
                py = ny;
            }
            /* Curling gust tip */
            gfx_draw_circle(fb, px, py - 4, 4, c_hi, false);
        }
    } else {
        /* 8. Flying Leaves: tumbling/spinning leaf silhouettes swirling in the wind */
        for (int i = 0; i < 14; i++) {
            uint32_t h = zn_hash((uint32_t)(i * 91 + 31));
            int lx = zn_wrap((int)(h % 260u) + (int)(frame * 2u) + ((gfx_sin10((uint16_t)((frame * 9u + i * 80u) & 1023u)) * 14) >> 12), 260) - 10;
            int ly = zn_wrap((int)((h >> 5) % 260u) + sc + (int)(frame >> 1), 260) - 10;
            uint16_t a = (uint16_t)((frame * 14u + i * 117u) & 1023u);
            uint16_t lc = (i & 1) ? c_hi : c_lo;
            zn_rot_line(fb, lx, ly, -6, 0,  6, 0, a, lc, false);
            zn_rot_line(fb, lx, ly, -5, 0,  0, -3, a, lc, false);
            zn_rot_line(fb, lx, ly,  0, -3, 5, 0, a, lc, false);
            zn_rot_line(fb, lx, ly, -5, 0,  0,  3, a, lc, false);
            zn_rot_line(fb, lx, ly,  0,  3, 5, 0, a, lc, false);
        }
    }
}

/* ============================================================================
 * LAYER 5 (Top): MAIN CHARACTER (K1: 1..8 — EVERY CHARACTER HAS A SPECIAL ACTION!)
 * 1=Plane, 2=Helicopter, 3=UFO, 4=Phoenix,
 * 5=Big Bee, 6=Flying Pig, 7=3 Circles, 8=Groover
 * ============================================================================ */
static void zn_draw_main_char(uint16_t *fb, uint8_t opt, uint32_t frame, uint8_t e_main,
                              uint8_t act_t, uint16_t col, uint16_t dim) {
    if (opt == 0u) return;

    /* Subtle hover bob & lateral sway */
    int sway_x = (gfx_sin10((uint16_t)((frame * 7u) & 1023u)) * 10) >> 12;
    int bob_y  = (gfx_cos10((uint16_t)((frame * 11u) & 1023u)) * 4) >> 12;
    int cx = ZN_HERO_X + sway_x;
    int cy = ZN_HERO_Y + bob_y;
    bool act = (act_t > 0u);
    /* Action progress 0..96 -> angle 0..1023 */
    uint16_t act_a = act ? (uint16_t)(((96u - (uint32_t)act_t) * 1024u) / 96u) : 0u;
    int pulse = e_main >> 5;

    if (opt == 1u) {
        /* 1. Plane: top-down starfighter; SPECIAL: 360° barrel roll + twin upward lasers */
        int roll_scale = act ? (gfx_cos10(act_a) >> 4) : 256; /* -256..+256 */
        int ws = (26 * roll_scale) / 256; /* Wing span foreshortened during barrel roll */
        if (ws < 0) ws = -ws;
        if (ws < 4) ws = 4;
        int ts = (11 * ws) / 26;
        /* Fuselage */
        gfx_draw_line(fb, cx, cy - 22, cx - 4, cy + 16, col, false);
        gfx_draw_line(fb, cx, cy - 22, cx + 4, cy + 16, col, false);
        gfx_hline(fb, cx - 4, cx + 4, cy + 16, col);
        /* Swept delta wings */
        gfx_draw_line(fb, cx - 3, cy - 8, cx - ws, cy + 8, col, false);
        gfx_draw_line(fb, cx - ws, cy + 8, cx - 4, cy + 12, col, false);
        gfx_draw_line(fb, cx + 3, cy - 8, cx + ws, cy + 8, col, false);
        gfx_draw_line(fb, cx + ws, cy + 8, cx + 4, cy + 12, col, false);
        /* Tail fins & canopy */
        gfx_draw_line(fb, cx - 3, cy + 12, cx - ts, cy + 20, dim, false);
        gfx_draw_line(fb, cx + 3, cy + 12, cx + ts, cy + 20, dim, false);
        gfx_draw_diamond(fb, cx, cy - 7, 2, 5, dim, false);
        /* Twin afterburners */
        int fl = 6 + ((int)(frame & 3u) * 2) + pulse;
        gfx_draw_line(fb, cx - 2, cy + 17, cx - 2, cy + 17 + fl, col, true);
        gfx_draw_line(fb, cx + 2, cy + 17, cx + 2, cy + 17 + fl, col, true);
        /* Special Action: twin upward plasma laser volley */
        if (act) {
            int l_off = ((96 - (int)act_t) * 5) % 140;
            gfx_vline(fb, cx - ws / 2, zn_clamp(cy - 12 - l_off, 0, 239), zn_clamp(cy - 12 - l_off + 24, 0, 239), col);
            gfx_vline(fb, cx + ws / 2, zn_clamp(cy - 12 - l_off, 0, 239), zn_clamp(cy - 12 - l_off + 24, 0, 239), col);
            gfx_draw_circle(fb, cx, cy, 24 + (act_t & 7u), dim, true);
        }
    } else if (opt == 2u) {
        /* 2. Helicopter: top-down chopper; SPECIAL: 360° hover spin + shockwave rings */
        uint16_t body_a = act ? act_a : 0u;
        /* Fuselage + cockpit + tail boom + horizontal stabilizer */
        zn_rot_line(fb, cx, cy, -6, -12,  6, -12, body_a, col, false);
        zn_rot_line(fb, cx, cy, -6, -12, -8,   4, body_a, col, false);
        zn_rot_line(fb, cx, cy,  6, -12,  8,   4, body_a, col, false);
        zn_rot_line(fb, cx, cy, -8,   4, -4,  11, body_a, col, false);
        zn_rot_line(fb, cx, cy,  8,   4,  4,  11, body_a, col, false);
        zn_rot_line(fb, cx, cy, -4,  11,  4,  11, body_a, col, false);
        /* Tail boom + tail rotor */
        zn_rot_line(fb, cx, cy,  0,  11,  0,  28, body_a, col, false);
        zn_rot_line(fb, cx, cy, -7,  24,  7,  24, body_a, dim, false);
        zn_rot_line(fb, cx, cy,  3,  26,  3,  31, body_a, col, false);
        /* Landing skids */
        zn_rot_line(fb, cx, cy, -11, -9, -11, 10, body_a, dim, false);
        zn_rot_line(fb, cx, cy,  11, -9,  11, 10, body_a, dim, false);
        /* Spinning 4-blade main rotor */
        uint16_t rot_a = (uint16_t)((frame * (act ? 76u : 46u)) & 1023u);
        zn_rot_line(fb, cx, cy - 2, -26, 0, 26, 0, rot_a, col, true);
        zn_rot_line(fb, cx, cy - 2, 0, -26, 0, 26, rot_a, col, true);
        gfx_draw_circle(fb, cx, cy - 2, 26, rgb565_scale(dim, 110), false);
        gfx_fill_circle(fb, cx, cy - 2, 3, col);
        /* Special Action: expanding rotor shockwave rings */
        if (act) {
            int sr = 18 + ((96 - (int)act_t) % 36) * 2;
            gfx_draw_circle(fb, cx, cy, sr, col, true);
            gfx_draw_circle(fb, cx, cy, sr / 2 + 8, dim, true);
        }
    } else if (opt == 3u) {
        /* 3. UFO: flying saucer; SPECIAL: pulsing concentric warp rings + hyper rim strobe */
        int r_outer = 21 + (pulse >> 1);
        gfx_draw_circle(fb, cx, cy, r_outer, col, false);
        gfx_draw_circle(fb, cx, cy, r_outer - 5, dim, false);
        gfx_draw_circle(fb, cx, cy, 9, col, false);
        gfx_draw_circle(fb, cx, cy, 4, dim, false);
        /* 8 orbiting rim lights */
        uint16_t spd = act ? 36u : 12u;
        for (int i = 0; i < 8; i++) {
            uint16_t a = (uint16_t)((i * 128u + frame * spd) & 1023u);
            int lx = cx + ((gfx_cos10(a) * (r_outer - 3)) >> 12);
            int ly = cy + ((gfx_sin10(a) * (r_outer - 3)) >> 12);
            gfx_fill_circle(fb, lx, ly, (act && ((i + (int)frame) & 1)) ? 3 : 2, col);
        }
        /* Special Action: pulsing concentric warp rings */
        if (act) {
            for (int w = 0; w < 3; w++) {
                int wr = r_outer + 6 + (((96 - (int)act_t) * 2 + w * 22) % 64);
                gfx_draw_circle(fb, cx, cy, wr, (w == 0) ? col : dim, true);
            }
        }
    } else if (opt == 4u) {
        /* 4. Phoenix: fiery top-down bird; SPECIAL: blazing solar wing-flare burst */
        int flap = (gfx_sin10((uint16_t)((frame * (act ? 38u : 22u)) & 1023u)) * (act ? 12 : 7)) >> 12;
        int span = act ? 34 : 27;
        /* Body & glowing crest */
        gfx_draw_diamond(fb, cx, cy, 6, 15, col, false);
        gfx_draw_line(fb, cx, cy - 15, cx - 4, cy - 22, col, true);
        gfx_draw_line(fb, cx, cy - 15, cx,     cy - 25, col, true);
        gfx_draw_line(fb, cx, cy - 15, cx + 4, cy - 22, col, true);
        /* Sweeping layered feathered wings */
        gfx_draw_line(fb, cx - 5, cy - 4, cx - span, cy - 8 + flap, col, true);
        gfx_draw_line(fb, cx - span, cy - 8 + flap, cx - span + 6, cy + 6 + flap / 2, col, false);
        gfx_draw_line(fb, cx - span + 6, cy + 6 + flap / 2, cx - 5, cy + 8, dim, false);
        gfx_draw_line(fb, cx + 5, cy - 4, cx + span, cy - 8 + flap, col, true);
        gfx_draw_line(fb, cx + span, cy - 8 + flap, cx + span - 6, cy + 6 + flap / 2, col, false);
        gfx_draw_line(fb, cx + span - 6, cy + 6 + flap / 2, cx + 5, cy + 8, dim, false);
        /* Feather notches */
        gfx_draw_line(fb, cx - 12, cy - 2 + flap / 3, cx - 18, cy + 9, dim, false);
        gfx_draw_line(fb, cx + 12, cy - 2 + flap / 3, cx + 18, cy + 9, dim, false);
        /* Flowing triple tail plumes */
        int tw = (gfx_sin10((uint16_t)((frame * 18u) & 1023u)) * 5) >> 12;
        gfx_draw_line(fb, cx, cy + 15, cx + tw, cy + 32 + pulse, col, true);
        gfx_draw_line(fb, cx - 3, cy + 14, cx - 10 + tw / 2, cy + 28, dim, false);
        gfx_draw_line(fb, cx + 3, cy + 14, cx + 10 + tw / 2, cy + 28, dim, false);
        /* Special Action: solar wing-flare sunburst + trailing embers */
        if (act) {
            int br = 24 + ((96 - (int)act_t) % 24);
            gfx_draw_circle(fb, cx, cy, br, col, true);
            for (int k = 0; k < 12; k++) {
                uint16_t a = (uint16_t)((k * 85u + frame * 10u) & 1023u);
                gfx_draw_line(fb, cx + ((gfx_cos10(a) * 14) >> 12), cy + ((gfx_sin10(a) * 14) >> 12),
                                  cx + ((gfx_cos10(a) * (br + 12)) >> 12), cy + ((gfx_sin10(a) * (br + 12)) >> 12), col, true);
            }
        }
    } else if (opt == 5u) {
        /* 5. Big Bee: striped top-down bumblebee; SPECIAL: figure-8 waggle dance + pollen stars */
        int bx = cx, by = cy;
        if (act) {
            bx += (gfx_sin10(act_a) * 26) >> 12;
            by += (gfx_sin10((uint16_t)((act_a * 2u) & 1023u)) * 12) >> 12;
        }
        /* Rapid translucent double wings */
        int wf = (int)((frame & 1u) ? 5 : -4);
        gfx_draw_circle(fb, bx - 14, by - 3 + wf / 2, 10, dim, true);
        gfx_draw_circle(fb, bx + 14, by - 3 - wf / 2, 10, dim, true);
        gfx_draw_circle(fb, bx - 11, by + 6 - wf / 2, 7, dim, false);
        gfx_draw_circle(fb, bx + 11, by + 6 + wf / 2, 7, dim, false);
        /* Plump oval striped body */
        gfx_fill_circle(fb, bx, by + 4, 10, dim);
        gfx_draw_circle(fb, bx, by + 4, 10, col, false);
        gfx_hline(fb, bx - 9, bx + 9, by, col);
        gfx_hline(fb, bx - 10, bx + 10, by + 4, col);
        gfx_hline(fb, bx - 8, bx + 8, by + 8, col);
        /* Head, antennae & stinger */
        gfx_draw_circle(fb, bx, by - 9, 6, col, false);
        gfx_draw_line(fb, bx - 3, by - 14, bx - 8, by - 21, col, false);
        gfx_draw_line(fb, bx + 3, by - 14, bx + 8, by - 21, col, false);
        gfx_draw_line(fb, bx, by + 14, bx, by + 20, col, false);
        /* Special Action: glowing pollen stars bursting outward */
        if (act) {
            for (int k = 0; k < 6; k++) {
                uint16_t a = (uint16_t)((k * 170u + frame * 14u) & 1023u);
                int pr = 18 + ((96 - (int)act_t) + k * 7) % 28;
                zn_draw_star(fb, bx + ((gfx_cos10(a) * pr) >> 12), by + ((gfx_sin10(a) * pr) >> 12), 4, col);
            }
        }
    } else if (opt == 6u) {
        /* 6. Flying Pig: top-down winged pig; SPECIAL: joyful turbo-flap spin + stars */
        uint16_t pa = act ? act_a : 0u;
        int wf = (gfx_sin10((uint16_t)((frame * (act ? 48u : 26u)) & 1023u)) * 6) >> 12;
        /* Chubby pig body */
        gfx_draw_circle(fb, cx, cy + 2, 12, col, false);
        gfx_draw_circle(fb, cx, cy - 11, 7, col, false);
        /* Snout & nostrils */
        zn_rot_line(fb, cx, cy, -4, -19, 4, -19, pa, col, false);
        zn_rot_line(fb, cx, cy, -4, -19, -4, -16, pa, col, false);
        zn_rot_line(fb, cx, cy,  4, -19,  4, -16, pa, col, false);
        /* Floppy ears */
        zn_rot_line(fb, cx, cy, -6, -12, -12, -16, pa, dim, false);
        zn_rot_line(fb, cx, cy,  6, -12,  12, -16, pa, dim, false);
        /* Curly tail */
        zn_rot_line(fb, cx, cy,  0,  14,  4,  18, pa, dim, false);
        zn_rot_line(fb, cx, cy,  4,  18, -2,  21, pa, dim, false);
        /* Angel wings */
        zn_rot_line(fb, cx, cy, -11,  0, -28, -8 + wf, pa, col, true);
        zn_rot_line(fb, cx, cy, -28, -8 + wf, -22, 8 + wf / 2, pa, col, false);
        zn_rot_line(fb, cx, cy, -22,  8 + wf / 2, -11, 7, pa, dim, false);
        zn_rot_line(fb, cx, cy,  11,  0,  28, -8 + wf, pa, col, true);
        zn_rot_line(fb, cx, cy,  28, -8 + wf,  22, 8 + wf / 2, pa, col, false);
        zn_rot_line(fb, cx, cy,  22,  8 + wf / 2,  11, 7, pa, dim, false);
        /* Special Action: turbo sparkles around the pig */
        if (act) {
            for (int k = 0; k < 5; k++) {
                uint16_t sa = (uint16_t)((k * 204u + frame * 18u) & 1023u);
                int sr = 26 + ((int)act_t & 15);
                zn_draw_star(fb, cx + ((gfx_cos10(sa) * sr) >> 12), cy + ((gfx_sin10(sa) * sr) >> 12), 4, col);
            }
        }
    } else if (opt == 7u) {
        /* 7. 3 Circles revolving around each other; SPECIAL: supernova slingshot + energy triangle */
        int orbit_r = 16 + pulse + (act ? ((gfx_sin10((uint16_t)(act_a >> 1)) * 18) >> 12) : 0);
        uint16_t base_a = (uint16_t)((frame * (act ? 34u : 14u)) & 1023u);
        int ox[3], oy[3];
        for (int i = 0; i < 3; i++) {
            uint16_t a = (uint16_t)((base_a + (uint16_t)(i * 341u)) & 1023u);
            ox[i] = cx + ((gfx_cos10(a) * orbit_r) >> 12);
            oy[i] = cy + ((gfx_sin10(a) * orbit_r) >> 12);
            /* Orbital trail dot */
            uint16_t ta = (uint16_t)((a - 48u) & 1023u);
            gfx_draw_circle(fb, cx + ((gfx_cos10(ta) * orbit_r) >> 12),
                            cy + ((gfx_sin10(ta) * orbit_r) >> 12), 5, dim, false);
            /* Main revolving orb */
            gfx_draw_circle(fb, ox[i], oy[i], 9, col, true);
            gfx_fill_circle(fb, ox[i], oy[i], 3, col);
        }
        gfx_draw_circle(fb, cx, cy, orbit_r, rgb565_scale(dim, 95), false);
        /* Special Action: glowing energy triangle + central supernova ring */
        if (act) {
            gfx_draw_line(fb, ox[0], oy[0], ox[1], oy[1], col, true);
            gfx_draw_line(fb, ox[1], oy[1], ox[2], oy[2], col, true);
            gfx_draw_line(fb, ox[2], oy[2], ox[0], oy[0], col, true);
            gfx_draw_circle(fb, cx, cy, orbit_r + 12, col, true);
        }
    } else {
        /* 8. Groover: top-down person flying with arms stretched wide; SPECIAL: spinning star-dive */
        uint16_t ga = act ? act_a : (uint16_t)(((gfx_sin10((uint16_t)((frame * 9u) & 1023u)) * 32) >> 12) & 1023u);
        int arm_w = 27 + (pulse >> 1);
        /* Head */
        int hx = cx + (int)((0 * gfx_cos10(ga) - (-15) * gfx_sin10(ga)) >> 12);
        int hy = cy + (int)((0 * gfx_sin10(ga) + (-15) * gfx_cos10(ga)) >> 12);
        gfx_draw_circle(fb, hx, hy, 5, col, false);
        /* Torso */
        zn_rot_line(fb, cx, cy,  0, -10,  0,  9, ga, col, false);
        zn_rot_line(fb, cx, cy, -5,  -7,  5, -7, ga, col, false);
        /* Arms stretched wide to the sides! */
        zn_rot_line(fb, cx, cy, -5, -7, -arm_w, -4, ga, col, true);
        zn_rot_line(fb, cx, cy,  5, -7,  arm_w, -4, ga, col, true);
        /* Hands */
        zn_rot_line(fb, cx, cy, -arm_w, -7, -arm_w, -1, ga, col, false);
        zn_rot_line(fb, cx, cy,  arm_w, -7,  arm_w, -1, ga, col, false);
        /* Flowing cape / scarf fluttering behind */
        int flutter = (gfx_sin10((uint16_t)((frame * 26u) & 1023u)) * 5) >> 12;
        zn_rot_line(fb, cx, cy, -5, -6, -12 + flutter, 16, ga, dim, false);
        zn_rot_line(fb, cx, cy,  5, -6,  12 + flutter, 16, ga, dim, false);
        zn_rot_line(fb, cx, cy, -12 + flutter, 16, 12 + flutter, 16, ga, dim, false);
        /* Trailing legs */
        zn_rot_line(fb, cx, cy,  0,  9, -6, 24, ga, col, false);
        zn_rot_line(fb, cx, cy,  0,  9,  6, 24, ga, col, false);
        /* Special Action: concentric groove aura + star-dive bursts */
        if (act) {
            int ar = 22 + ((96 - (int)act_t) % 24);
            gfx_draw_circle(fb, cx, cy, ar, col, true);
            zn_draw_star(fb, cx - 24, cy - 16, 4, col);
            zn_draw_star(fb, cx + 24, cy + 16, 4, col);
        }
    }
}

/* ============================================================================
 * Main Zenith World Scene Entry Point
 * ============================================================================ */
static void scene_zenith_render(uint16_t *fb, const viz_frame_t *f, const viz_scene_ctx_t *ctx) {
    uint8_t main_opt  = (uint8_t)(((uint16_t)f->params[0] * 9u) >> 8); /* 0=None, 1..8 */
    uint8_t bg_opt    = (uint8_t)(((uint16_t)f->params[1] * 9u) >> 8); /* 0=None, 1..8 */
    uint8_t tropo_opt = (uint8_t)(((uint16_t)f->params[2] * 9u) >> 8); /* 0=None, 1..8 */
    uint8_t gnd_opt   = (uint8_t)(((uint16_t)f->params[3] * 9u) >> 8); /* 0=None, 1..8 */
    uint8_t viz_opt   = (uint8_t)(((uint16_t)f->params[4] * 9u) >> 8); /* 0=None, 1..8 */
    uint16_t speed    = (uint16_t)(32u + (((uint16_t)f->params[5] * 160u) >> 8)); /* 25%..175% smooth scroll */
    uint8_t opacity   = f->params[6];
    const zn_theme_t *th = zn_get_theme(f->params[7]);

    if (f->flags & VIZ_FLAG_LFO_DRIFT) {
        speed = (uint16_t)(speed + ((ctx->lfo_phase * 20u) >> 8));
    }
    g_zn_dist += speed;
    uint32_t dist_px = g_zn_dist >> 8;

    /* Frequency-split layer energy from the 16 FFT bands */
    uint8_t e_gnd   = zn_band_avg(f, ctx, 0, 2);
    uint8_t e_tropo = zn_band_avg(f, ctx, 3, 5);
    uint8_t e_bg    = zn_band_avg(f, ctx, 6, 9);
    uint8_t e_main  = zn_band_avg(f, ctx, 10, 15);
    if (f->flags & VIZ_FLAG_BEAT_PUNCH) {
        uint16_t boost = f->beat_pulse >> 2;
        e_main = (e_main + boost > 255u) ? 255u : (uint8_t)(e_main + boost);
    }

    /* Theme colors (K8) or active Vizard palette override */
    uint16_t gnd_col   = (f->palette_id == 0u) ? zn_phosphor_rgb565(th->c_ground) : viz_palette_sample(f->palette_id, 148);
    uint16_t viz_col   = (f->palette_id == 0u) ? zn_phosphor_rgb565(th->c_viz)    : viz_palette_sample(f->palette_id, 232);
    uint16_t tropo_col = (f->palette_id == 0u) ? zn_phosphor_rgb565(th->c_tropo)  : viz_palette_sample(f->palette_id, 184);
    uint16_t bg_col    = (f->palette_id == 0u) ? zn_phosphor_rgb565(th->c_bg)     : viz_palette_sample(f->palette_id, 212);
    uint16_t main_col  = (f->palette_id == 0u) ? zn_phosphor_rgb565(th->c_main)   : viz_palette_sample(f->palette_id, 250);

    /* Special action scheduler: fires ~1s after selecting a character, every ~3s, or on beat drops */
    if (main_opt != g_zn_last_main) {
        g_zn_last_main = main_opt;
        g_zn_act_t = 0u;
        g_zn_act_cd = 60u;
    }
    if (g_zn_act_t > 0u) {
        g_zn_act_t--;
        if (g_zn_act_t == 0u) g_zn_act_cd = 180u;
    } else if (main_opt > 0u) {
        if (g_zn_act_cd > 0u) g_zn_act_cd--;
        if (g_zn_act_cd == 0u || (f->beat_pulse > 175u && g_zn_act_cd < 90u)) {
            g_zn_act_t = 96u; /* ~1.6s at 60fps */
        }
    }

    /* Composite bottom-to-top: Backdrop -> Ground -> Visualizer -> Background -> Troposphere -> Main */
    zn_draw_backdrop(fb, th);
    zn_draw_ground(fb, gnd_opt, dist_px, ctx->frame_num, e_gnd, gnd_col);
    zn_draw_visualizer(fb, viz_opt, dist_px, f, ctx, viz_col, rgb565_scale(viz_col, 130));
    zn_draw_background(fb, bg_opt, dist_px, ctx->frame_num, e_bg, bg_col, rgb565_scale(bg_col, 125));
    zn_draw_troposphere(fb, tropo_opt, dist_px, ctx->frame_num, e_tropo, opacity, tropo_col, rgb565_scale(tropo_col, 120));
    zn_draw_main_char(fb, main_opt, ctx->frame_num, e_main, g_zn_act_t, main_col, rgb565_scale(main_col, 135));

    if (f->flags & VIZ_FLAG_FX_TRAILS) {
        for (int y = 1; y < VIZ_DISP_HEIGHT; y += 3) {
            uint16_t *row = fb + y * VIZ_DISP_WIDTH;
            for (int x = 0; x < VIZ_DISP_WIDTH; x++) row[x] = rgb565_scale(row[x], 200u);
        }
    }
}

const viz_scene_t g_scene_zenith = {
    .name = "ZENITH WORLD",
    .param_labels = { "MAIN", "BG", "TROPO", "GRND", "VIZ", "SPEED", "OPAC", "THEME" },
    .init = scene_zenith_init,
    .render = scene_zenith_render
};
