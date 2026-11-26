#include "scene_common.h"
#include <string.h>

/* ============================================================================
 * Scene 5: Horizon World (Composable 5-Layer Retro-Phosphor Parallax Scene)
 * Every layer supports 0=None + all fmviz choices mapped cleanly to K1-K8:
 *   K1: Main Character (0=None, 1=Car, 2=Groover, 3=Cowboy, 4=Bike, 5=DirtBike)
 *   K2: Background     (0=None, 1=Trees, 2=Street, 3=Animals, 4=Shapes, 5=Choir)
 *   K3: Landscape      (0=None, 1=Mountains, 2=City, 3=Ocean, 4=Psychedelic)
 *   K4: Sky & Weather  (0=None, 1=Sun, 2=Rain/Moon, 3=Space, 4=Fireworks, 5=Snow)
 *   K5: Audio Viz      (0=None, 1=Bars, 2=Wave, 3=3D Mesh, 4=Vector, 5=Radial, 6=Tunnel, 7=Waterfall)
 *   K6: Scroll Speed   (25%..200%)
 *   K7: Land Opacity   (0%..100% viz overlap reveal)
 *   K8: Overall Theme  (8 cohesive themes: Classic..Paper CRT)
 * ============================================================================ */
#define HW_ROAD_Y 186
#define HW_MESH_ROWS 12
#define HW_MESH_COLS 16
#define HW_MAX_DROPS 6

typedef struct {
    int8_t  gx;   /* 0..15 */
    int8_t  gz;   /* 0..11 */
    int16_t age;  /* <0 falling, >=0 rippling */
    uint8_t amp;
} hw_drop_t;

static uint8_t   g_hw_mesh[HW_MESH_ROWS][HW_MESH_COLS];
static uint32_t  g_hw_dist = 0; /* Q8 scrolling distance */
static hw_drop_t g_hw_drops[HW_MAX_DROPS];
static uint8_t   g_hw_drop_cd = 0;
static uint8_t   g_hw_act_t = 0;   /* >0 while character special action is active */
static uint8_t   g_hw_act_cd = 60; /* Triggers ~1s after selecting a character */
static uint8_t   g_hw_last_main = 0xFFu;

static int hw_isqrt(int x) {
    if (x <= 0) return 0;
    int r = 0;
    while ((r + 1) * (r + 1) <= x) r++;
    return r;
}

static inline uint32_t hw_hash(uint32_t n) {
    n = (n ^ 61u) ^ (n >> 16);
    n += (n << 3);
    n ^= (n >> 4);
    n *= 0x27D4EB2Du;
    return n ^ (n >> 15);
}

static inline int hw_wrap(int v, int m) {
    int r = v % m;
    return (r < 0) ? (r + m) : r;
}

static uint8_t hw_band_avg(const viz_frame_t *f, const viz_scene_ctx_t *ctx, int lo, int hi) {
    uint32_t sum = 0;
    int cnt = hi - lo + 1;
    for (int i = lo; i <= hi; i++) sum += apply_gain(f->bands[i], ctx->master_gain);
    return (uint8_t)(sum / (uint32_t)cnt);
}

static void hw_fill_tri_down(uint16_t *fb, int x_peak, int y_peak, int x_l, int x_r, int y_base, uint16_t col) {
    if (y_base <= y_peak) return;
    int h = y_base - y_peak;
    for (int y = y_peak; y <= y_base; y++) {
        if ((unsigned)y >= VIZ_DISP_HEIGHT) continue;
        int dy = y - y_peak;
        int lx = x_peak + ((x_l - x_peak) * dy) / h;
        int rx = x_peak + ((x_r - x_peak) * dy) / h;
        if (lx > rx) { int t = lx; lx = rx; rx = t; }
        gfx_hline(fb, lx, rx, y, col);
    }
}

static void scene_horizon_init(void) {
    memset(g_hw_mesh, 0, sizeof(g_hw_mesh));
    memset(g_hw_drops, 0, sizeof(g_hw_drops));
    g_hw_dist = 0;
    g_hw_drop_cd = 0;
    g_hw_act_t = 0;
    g_hw_act_cd = 60;
    g_hw_last_main = 0xFFu;
}

/* 6 phosphor accent colors + 8 cohesive overall themes matching fmviz */
typedef struct {
    uint16_t bd_top;
    uint16_t bd_bot;
    uint8_t  c_main;
    uint8_t  c_bg;
    uint8_t  c_land;
    uint8_t  c_viz;
    uint8_t  c_sky;
} hw_theme_t;

static uint16_t hw_phosphor_rgb565(uint8_t idx) {
    static const uint16_t k_pal[12] = {
        0xA79Au, /* 0: Mint phosphor    #a5f1d2 */
        0x8659u, /* 1: Ice blue         #81c9cf */
        0xFB32u, /* 2: Hot pink         #ff6595 */
        0xF64Fu, /* 3: Amber terminal   #f6c978 */
        0xB51Du, /* 4: Violet haze      #b3a0ee */
        0xE73Bu, /* 5: Paper white      #e0e5dd */
        0xF9EFu, /* 6: Neon coral       #ff3d7f */
        0x079Fu, /* 7: Electric cyan    #00f0ff */
        0xCFE5u, /* 8: Acid lime        #c8ff2e */
        0xFC45u, /* 9: Tangerine flare  #ff8a2b */
        0xFEC7u, /* 10: Solar yellow    #ffd83b */
        0xDB3Fu  /* 11: Hyper magenta   #d966ff */
    };
    return k_pal[idx % 12u];
}

static const hw_theme_t *hw_get_theme(uint8_t k8) {
    static const hw_theme_t k_themes[16] = {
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

static void hw_draw_backdrop(uint16_t *fb, const hw_theme_t *th) {
    if (th->bd_top == th->bd_bot) {
        gfx_clear(fb, th->bd_top);
        return;
    }
    for (int y = 0; y < VIZ_DISP_HEIGHT; y++) {
        uint8_t t = (uint8_t)((y * 255) / (VIZ_DISP_HEIGHT - 1));
        gfx_hline(fb, 0, VIZ_DISP_WIDTH - 1, y, rgb565_lerp(th->bd_top, th->bd_bot, t));
    }
}

static void hw_draw_sky(uint16_t *fb, uint8_t sky_opt, uint32_t dist_px, uint32_t frame,
                        uint8_t e_sky, uint16_t col, uint16_t dim) {
    if (sky_opt == 0u) return;
    int off = (int)((dist_px * 3u) >> 4);
    for (int i = 0; i < 24; i++) {
        int sx = hw_wrap((int)(hw_hash((uint32_t)i + 1u) % 260u) - off, 260) - 10;
        int sy = 14 + (int)(hw_hash((uint32_t)i + 301u) % 112u);
        uint16_t sc = ((frame + (uint32_t)i * 7u) & 16u) ? col : dim;
        gfx_put_pixel(fb, sx, sy, sc);
    }
    int cx = 68; /* Left-balanced celestial body (0.28W) matching fmviz */
    int r_boost = (int)(e_sky >> 5);
    if (sky_opt == 1u) {
        /* Striped synthwave sun + outer halo + rotating sun rays + flapping birds + clouds */
        int cy = 68, r = 24 + r_boost;
        gfx_draw_circle(fb, cx, cy, r + 5, dim, false);
        for (int ray = 0; ray < 12; ray++) {
            uint16_t a = (uint16_t)((ray * 1024 / 12 + (int)(frame >> 1)) & 1023u);
            int r0 = r + 4, r1 = r + ((ray & 1) ? 9 : 13);
            gfx_draw_line(fb, cx + ((gfx_cos10(a) * r0) >> 12), cy + ((gfx_sin10(a) * r0) >> 12),
                              cx + ((gfx_cos10(a) * r1) >> 12), cy + ((gfx_sin10(a) * r1) >> 12), dim, false);
        }
        for (int dy = -r; dy <= r; dy += 3) {
            int dx2 = r * r - dy * dy;
            if (dx2 <= 0) continue;
            int dx = 0;
            while ((dx + 1) * (dx + 1) <= dx2) dx++;
            gfx_hline(fb, cx - dx, cx + dx, cy + dy, col);
            if (dy < 4) gfx_hline(fb, cx - dx, cx + dx, cy + dy + 1, col);
        }
        for (int b = 0; b < 3; b++) {
            int bx = hw_wrap(136 + b * 24 - (int)(frame >> 1), 260) - 10;
            int by = 44 + b * 9;
            int fl = ((frame + (uint32_t)b * 5u) & 8u) ? -3 : 2;
            gfx_draw_line(fb, bx - 5, by + fl, bx, by, dim, false);
            gfx_draw_line(fb, bx, by, bx + 5, by + fl, dim, false);
        }
        for (int c = 0; c < 4; c++) {
            int clx = hw_wrap(24 + c * 74 - off, 280) - 20;
            int cly = 42 + (c % 2) * 30;
            gfx_hline(fb, clx - 18, clx + 18, cly, dim);
            gfx_hline(fb, clx - 10, clx + 12, cly - 5, dim);
            gfx_hline(fb, clx - 14, clx + 14, cly + 4, dim);
        }
    } else if (sky_opt == 2u) {
        /* Moon + halo + craters + clouds + periodic forked lightning bolt on right */
        int cy = 58, r = 18 + (r_boost >> 1);
        gfx_draw_circle(fb, cx, cy, r + 5, rgb565_scale(dim, 120), false);
        gfx_draw_circle(fb, cx, cy, r, col, true);
        gfx_draw_circle(fb, cx - 6, cy - 4, 4, dim, false);
        gfx_draw_circle(fb, cx + 5, cy + 5, 3, dim, false);
        for (int c = 0; c < 3; c++) {
            int clx = hw_wrap(40 + c * 84 - off, 280) - 20;
            int cly = 48 + (c % 2) * 26;
            gfx_hline(fb, clx - 20, clx + 20, cly, dim);
            gfx_hline(fb, clx - 12, clx + 14, cly - 5, dim);
        }
        if ((frame % 180u) >= 164u && (frame % 180u) < 176u) {
            int lx = 176;
            gfx_draw_line(fb, lx, 28, lx - 6, 52, col, true);
            gfx_draw_line(fb, lx - 6, 52, lx + 4, 58, col, true);
            gfx_draw_line(fb, lx + 4, 58, lx - 8, 92, col, true);
            gfx_draw_line(fb, lx - 8, 92, lx - 14, 118, col, true);
            gfx_draw_line(fb, lx - 6, 52, lx - 18, 68, dim, false);
        }
    } else if (sky_opt == 3u) {
        /* Deep space 3-ring planet + orbiting moon + right spiral galaxy + comet */
        int cy = 64, r = 18 + (r_boost >> 1);
        gfx_draw_circle(fb, cx, cy, r, col, true);
        for (int b = -10; b <= 10; b += 5) gfx_hline(fb, cx - r + 4, cx + r - 4, cy + b, dim);
        gfx_draw_line(fb, cx - r - 18, cy + 10, cx + r + 18, cy - 10, col, true);
        gfx_draw_line(fb, cx - r - 14, cy + 12, cx + r + 14, cy - 8, dim, false);
        uint16_t ma = (uint16_t)((frame * 8u) & 1023u);
        gfx_fill_circle(fb, cx + ((gfx_cos10(ma) * 32) >> 12), cy + ((gfx_sin10(ma) * 12) >> 12), 2, col);
        /* Right-side spinning spiral galaxy */
        int gx = 186, gy = 54;
        gfx_fill_circle(fb, gx, gy, 2, col);
        for (int arm = 0; arm < 2; arm++) {
            int px = gx, py = gy;
            for (int s = 1; s <= 10; s++) {
                uint16_t a = (uint16_t)((s * 60 + arm * 512 + (int)frame * 5) & 1023u);
                int nx = gx + ((gfx_cos10(a) * (s * 3)) >> 12);
                int ny = gy + ((gfx_sin10(a) * (s * 2)) >> 12);
                gfx_draw_line(fb, px, py, nx, ny, dim, false);
                px = nx; py = ny;
            }
        }
        int cmx = 240 - (int)((frame * 3u) % 300u);
        gfx_draw_line(fb, cmx, 32, cmx + 28, 24, col, true);
        gfx_draw_line(fb, cmx, 32, cmx + 22, 20, dim, false);
        gfx_fill_circle(fb, cmx, 32, 2, col);
    } else if (sky_opt == 4u) {
        /* Fireworks with launch trail + 3 burst styles */
        for (int i = 0; i < 5; i++) {
            uint32_t cyc = (frame + (uint32_t)i * 19u) % 64u;
            int fx = hw_wrap((int)(hw_hash((uint32_t)i + 400u) % 200u) + 20 - off, 220) + 10;
            int fy = 34 + (int)(hw_hash((uint32_t)i + 450u) % 58u);
            if (cyc < 12u) {
                int ty = 128 - (int)(((128 - fy) * (int)cyc) / 12);
                gfx_vline(fb, fx, ty, ty + 10, col);
                continue;
            }
            uint32_t b = cyc - 12u;
            int rad = (int)((b * (uint32_t)(30 + r_boost * 2)) / 52u);
            int grav = (int)((b * b) >> 7);
            uint16_t fc = rgb565_scale(col, (uint8_t)(255u - b * 4u));
            int kind = i % 3;
            for (int ray = 0; ray < 12; ray++) {
                uint16_t a = (uint16_t)((ray * 1024) / 12 + (kind == 1 ? (int)b * 6 : 0));
                int r0 = (kind == 2 && (ray & 1)) ? (rad >> 1) : ((rad * 3) >> 2);
                int x0 = fx + ((gfx_cos10(a) * r0) >> 12);
                int y0 = fy + ((gfx_sin10(a) * r0) >> 12) + grav;
                int x1 = fx + ((gfx_cos10(a) * rad) >> 12);
                int y1 = fy + ((gfx_sin10(a) * rad) >> 12) + grav;
                gfx_draw_line(fb, x0, y0, x1, y1, fc, true);
            }
        }
    } else if (sky_opt == 5u) {
        /* 5: Snowy sky: wind ribbons + overcast clouds (flakes drawn in precipitation pass) */
        for (int rb = 0; rb < 2; rb++) {
            int by = 28 + rb * 14, px = 0, py = by;
            for (int x = 0; x <= VIZ_DISP_WIDTH; x += 16) {
                uint16_t a = (uint16_t)((x * 4 + (int)frame * 6 + rb * 220) & 1023u);
                int y = by + ((gfx_sin10(a) * 6) >> 12);
                if (x > 0) gfx_draw_line(fb, px, py, x, y, dim, false);
                px = x; py = y;
            }
        }
        for (int c = 0; c < 4; c++) {
            int clx = hw_wrap(c * 72 - off - (int)frame, 290) - 25;
            int cly = 42 + (c % 3) * 18;
            gfx_hline(fb, clx - 20, clx + 20, cly, dim);
            gfx_hline(fb, clx - 11, clx + 13, cly - 5, col);
            gfx_hline(fb, clx - 15, clx + 15, cly + 4, dim);
        }
    } else if (sky_opt == 6u) {
        /* 6: Bottom of a gigantic alien mothership + sweeping tractor beam */
        int sx = 120, bw = 26 + (r_boost << 1);
        gfx_draw_line(fb, sx - 12, 48, sx - bw * 2, HW_ROAD_Y, dim, false);
        gfx_draw_line(fb, sx + 12, 48, sx + bw * 2, HW_ROAD_Y, dim, false);
        for (int r = 0; r < 4; r++) {
            int ry = 54 + hw_wrap((int)(frame * 2u) + r * 32, 126);
            int rw = 12 + ((ry - 54) * bw) / 70;
            gfx_hline(fb, sx - rw, sx + rw, ry, rgb565_scale(col, 140));
        }
        /* Concentric underside hull arcs */
        for (int ring = 0; ring < 3; ring++) {
            int rx = 114 - ring * 26, ry = 56 - ring * 13;
            int px = sx - rx, py = 4;
            for (int s = 1; s <= 16; s++) {
                uint16_t a = (uint16_t)((s * 512) / 16);
                int nx = sx - ((gfx_cos10(a) * rx) >> 12);
                int ny = 4 + ((gfx_sin10(a) * ry) >> 12);
                gfx_draw_line(fb, px, py, nx, ny, ring == 0 ? col : dim, ring == 0);
                px = nx; py = ny;
            }
        }
        /* Rotating perimeter lights + central glowing core */
        for (int i = 0; i < 8; i++) {
            uint16_t a = (uint16_t)(hw_wrap(i * 64 + (int)(frame * 2u), 512));
            int lx = sx - ((gfx_cos10(a) * 100) >> 12);
            int ly = 4 + ((gfx_sin10(a) * 48) >> 12);
            gfx_fill_circle(fb, lx, ly, ((frame + (uint32_t)i * 7u) & 8u) ? 2 : 1, col);
        }
        gfx_draw_circle(fb, sx, 44, 10 + (r_boost >> 1), col, true);
        gfx_fill_circle(fb, sx, 44, 4 + (r_boost >> 2), col);
    } else if (sky_opt == 7u) {
        /* 7: Inside the eye of a towering spiraling tornado */
        int ex = 120 + ((gfx_sin10((uint16_t)((frame * 4u) & 1023u)) * 12) >> 12);
        int ey = 26;
        gfx_draw_circle(fb, ex, ey, 16 + r_boost, col, true);
        gfx_draw_circle(fb, ex, ey, 9, dim, false);
        for (int r = 0; r < 8; r++) {
            int ry = ey + 10 + r * 14;
            int rx = 24 + r * 14;
            int wx = ex + ((gfx_sin10((uint16_t)((frame * 8u - (uint32_t)r * 70u) & 1023u)) * (4 + r * 2)) >> 12);
            uint16_t rc = (r < 3) ? col : dim;
            int px = wx + rx, py = ry;
            for (int s = 1; s <= 12; s++) {
                uint16_t a = (uint16_t)((s * 1024) / 12);
                int nx = wx + ((gfx_cos10(a) * rx) >> 12);
                int ny = ry + ((gfx_sin10(a) * (8 + r * 2)) >> 12);
                gfx_draw_line(fb, px, py, nx, ny, rc, false);
                px = nx; py = ny;
            }
        }
        /* Swirling debris streaks */
        for (int d = 0; d < 8; d++) {
            uint16_t a = (uint16_t)((frame * 18u + (uint32_t)d * 128u) & 1023u);
            int rad = 32 + d * 10;
            int dx = ex + ((gfx_cos10(a) * rad) >> 12);
            int dy = 38 + d * 12 + ((gfx_sin10(a) * 14) >> 12);
            gfx_draw_line(fb, dx - 3, dy - 1, dx + 4, dy + 2, col, true);
        }
    } else {
        /* 8: Buoyant soap bubbles rising across the sky */
        for (int i = 0; i < 18; i++) {
            int sp = 1 + (int)(hw_hash((uint32_t)i + 710u) % 2u);
            int r = 4 + (int)(hw_hash((uint32_t)i + 720u) % 9u) + (r_boost >> 2);
            int sway = (gfx_sin10((uint16_t)((frame * 10u + (uint32_t)i * 75u) & 1023u)) * 7) >> 12;
            int bx = hw_wrap((int)(hw_hash((uint32_t)i + 740u) % 240u) - (off >> 1) + sway, 240);
            int by = 152 - hw_wrap((int)(hw_hash((uint32_t)i + 750u) % 150u) + (int)frame * sp, 152);
            gfx_draw_circle(fb, bx, by, r, (i & 3) == 0 ? col : dim, (i & 3) == 0);
            gfx_put_pixel(fb, bx - (r >> 1), by - (r >> 1), col);
        }
    }
}

static void hw_draw_precipitation(uint16_t *fb, uint8_t sky_opt, uint32_t frame, uint16_t col, uint16_t dim) {
    if (sky_opt == 2u) {
        for (int i = 0; i < 32; i++) {
            int rx = hw_wrap((int)(hw_hash((uint32_t)i + 800u) % 240u) - (int)(frame * 2u), 240);
            int ry = hw_wrap((int)(hw_hash((uint32_t)i + 900u) % 240u) + (int)(frame * 7u), 240);
            gfx_draw_line(fb, rx, ry, rx - 3, ry + 8, dim, false);
        }
    } else if (sky_opt == 5u) {
        for (int i = 0; i < 36; i++) {
            int tier = i % 3;
            int sp = 1 + (int)(hw_hash((uint32_t)i + 760u) % 3u);
            int sway = (gfx_sin10((uint16_t)((frame * 14u + (uint32_t)i * 64u) & 1023u)) * (4 + tier * 2)) >> 12;
            int sx = hw_wrap((int)(hw_hash((uint32_t)i + 800u) % 240u) - (int)(frame >> 1) + sway, 240);
            int sy = hw_wrap((int)(hw_hash((uint32_t)i + 900u) % 240u) + (int)frame * sp, 240);
            if (tier == 0) {
                /* 6-arm crystal flake */
                gfx_hline(fb, sx - 3, sx + 3, sy, col);
                gfx_vline(fb, sx, sy - 3, sy + 3, col);
                gfx_draw_line(fb, sx - 2, sy - 2, sx + 2, sy + 2, dim, false);
                gfx_draw_line(fb, sx - 2, sy + 2, sx + 2, sy - 2, dim, false);
            } else if (tier == 1) {
                gfx_hline(fb, sx - 1, sx + 1, sy, dim);
                gfx_vline(fb, sx, sy - 1, sy + 1, dim);
            } else {
                gfx_put_pixel(fb, sx, sy, dim);
            }
        }
    } else if (sky_opt == 8u) {
        /* Foreground floating bubbles */
        for (int i = 0; i < 10; i++) {
            int r = 3 + (int)(hw_hash((uint32_t)i + 830u) % 6u);
            int sway = (gfx_sin10((uint16_t)((frame * 12u + (uint32_t)i * 90u) & 1023u)) * 6) >> 12;
            int bx = hw_wrap((int)(hw_hash((uint32_t)i + 850u) % 240u) + sway, 240);
            int by = 240 - hw_wrap((int)(hw_hash((uint32_t)i + 860u) % 240u) + (int)frame * 2, 240);
            gfx_draw_circle(fb, bx, by, r, dim, false);
            gfx_put_pixel(fb, bx - (r >> 1), by - (r >> 1), col);
        }
    }
}

static void hw_draw_visualizer(uint16_t *fb, uint8_t viz_opt, const viz_frame_t *f,
                               const viz_scene_ctx_t *ctx, uint16_t col, uint16_t dim) {
    if (viz_opt == 0u) return;
    if (viz_opt == 1u) {
        /* 1: 16 full-width spectrum bars resting on road horizon */
        int bw = VIZ_DISP_WIDTH / 16;
        for (int i = 0; i < 16; i++) {
            uint8_t v = apply_gain(f->bands[i], ctx->master_gain);
            int h = 2 + ((int)v * 84) / 255;
            int x = i * bw, y = HW_ROAD_Y - h;
            gfx_fill_rect(fb, x + 1, y, bw - 3, h, rgb565_scale(dim, 96));
            gfx_draw_rect(fb, x + 1, y, bw - 3, h, col);
            gfx_hline(fb, x + 1, x + bw - 3, y - 2, col);
        }
    } else if (viz_opt == 2u) {
        /* 2: Waveform */
        int mid_y = 122;
        gfx_hline(fb, 8, 232, mid_y, rgb565_scale(dim, 70));
        int px = 8, py = mid_y;
        for (int i = 0; i <= 48; i++) {
            int x = 8 + (i * 224) / 48;
            uint8_t b0 = apply_gain(f->bands[i & 15], ctx->master_gain);
            uint8_t b1 = apply_gain(f->bands[(i + 5) & 15], ctx->master_gain);
            uint16_t a = (uint16_t)((i * 42 + ctx->frame_num * 18u) & 1023u);
            int amp = 8 + (((int)b0 + (int)b1) >> 3);
            int y = mid_y - ((gfx_sin10(a) * amp) >> 12);
            if (i > 0) gfx_draw_line(fb, px, py, x, y, col, true);
            px = x; py = y;
        }
    } else if (viz_opt == 3u) {
        /* 3: 3D perspective traveling spectral mesh */
        for (int r = 0; r < HW_MESH_ROWS - 1; r++) memcpy(g_hw_mesh[r], g_hw_mesh[r + 1], HW_MESH_COLS);
        for (int c = 0; c < HW_MESH_COLS; c++) g_hw_mesh[HW_MESH_ROWS - 1][c] = apply_gain(f->bands[c], ctx->master_gain);
        int px[HW_MESH_ROWS][HW_MESH_COLS], py[HW_MESH_ROWS][HW_MESH_COLS];
        for (int r = 0; r < HW_MESH_ROWS; r++) {
            int z = 24 - r;
            int base_y = 104 + (r * (HW_ROAD_Y - 104)) / (HW_MESH_ROWS - 1);
            int span = (112 * 24) / z;
            for (int c = 0; c < HW_MESH_COLS; c++) {
                int nx = (c * 2 - (HW_MESH_COLS - 1));
                px[r][c] = 120 + (nx * span) / 15;
                int elev = ((int)g_hw_mesh[r][c] * 34) / (255 * z / 14 + 1);
                py[r][c] = base_y - elev;
            }
        }
        for (int r = 0; r < HW_MESH_ROWS; r++) {
            uint16_t rc = rgb565_scale(col, (uint8_t)(48u + (uint32_t)r * 18u));
            for (int c = 0; c < HW_MESH_COLS - 1; c++) gfx_draw_line(fb, px[r][c], py[r][c], px[r][c + 1], py[r][c + 1], rc, true);
        }
        for (int c = 0; c < HW_MESH_COLS; c += 2) {
            uint16_t cc = rgb565_scale(dim, 120u);
            for (int r = 0; r < HW_MESH_ROWS - 1; r++) gfx_draw_line(fb, px[r][c], py[r][c], px[r + 1][c], py[r + 1][c], cc, false);
        }
    } else if (viz_opt == 4u) {
        /* 4: Lissajous Vectorscope */
        int cx = 120, cy = 104, rad = 54;
        uint16_t grat = rgb565_scale(dim, 72);
        gfx_hline(fb, cx - rad, cx + rad, cy, grat);
        gfx_vline(fb, cx, cy - rad, cy + rad, grat);
        gfx_draw_circle(fb, cx, cy, rad, grat, false);
        int ratio = 2 + (int)((ctx->frame_num >> 7) % 3u);
        int px = cx, py = cy;
        for (int i = 0; i <= 64; i++) {
            uint16_t t = (uint16_t)((i * 1024) / 64);
            uint8_t b = apply_gain(f->bands[i & 15], ctx->master_gain);
            int amp = 18 + ((int)b * 34) / 255;
            uint16_t ax = (uint16_t)((t * 2u + ctx->frame_num * 10u) & 1023u);
            uint16_t ay = (uint16_t)((t * (uint32_t)ratio + ctx->frame_num * 6u) & 1023u);
            int x = cx + ((gfx_sin10(ax) * amp) >> 12);
            int y = cy - ((gfx_sin10(ay) * amp) >> 12);
            if (i > 0) gfx_draw_line(fb, px, py, x, y, col, true);
            px = x; py = y;
        }
    } else if (viz_opt == 5u) {
        /* 5: Radial Spectrum Halo */
        int cx = 120, cy = 108, base_r = 28;
        gfx_draw_circle(fb, cx, cy, 20, rgb565_scale(dim, 90), false);
        uint16_t spin = (uint16_t)((ctx->frame_num * 4u) & 1023u);
        int fx = 0, fy = 0, px = 0, py = 0;
        for (int i = 0; i < 16; i++) {
            uint16_t a = (uint16_t)((spin + (uint32_t)i * 64u) & 1023u);
            uint8_t v = apply_gain(f->bands[i], ctx->master_gain);
            int r_out = base_r + ((int)v * 44) / 255;
            int ix = cx + ((gfx_cos10(a) * base_r) >> 12);
            int iy = cy + ((gfx_sin10(a) * base_r) >> 12);
            int ox = cx + ((gfx_cos10(a) * r_out) >> 12);
            int oy = cy + ((gfx_sin10(a) * r_out) >> 12);
            gfx_draw_line(fb, ix, iy, ox, oy, dim, true);
            if (i == 0) { fx = ox; fy = oy; }
            else gfx_draw_line(fb, px, py, ox, oy, col, true);
            px = ox; py = oy;
        }
        gfx_draw_line(fb, px, py, fx, fy, col, true);
    } else if (viz_opt == 6u) {
        /* 6: 3D Frequency Tunnel */
        for (int r = 0; r < HW_MESH_ROWS - 1; r++) memcpy(g_hw_mesh[r], g_hw_mesh[r + 1], HW_MESH_COLS);
        for (int c = 0; c < HW_MESH_COLS; c++) g_hw_mesh[HW_MESH_ROWS - 1][c] = apply_gain(f->bands[c], ctx->master_gain);
        int cx = 120 + ((gfx_sin10((uint16_t)((ctx->frame_num * 6u) & 1023u)) * 12) >> 12);
        int cy = 110 + ((gfx_cos10((uint16_t)((ctx->frame_num * 5u) & 1023u)) * 8) >> 12);
        for (int r = 0; r < HW_MESH_ROWS; r += 2) {
            int rad_base = 12 + r * 9;
            uint16_t rc = rgb565_scale(col, (uint8_t)(60u + (uint32_t)r * 16u));
            uint16_t twist = (uint16_t)((ctx->frame_num * 3u + (uint32_t)r * 18u) & 1023u);
            int fx = 0, fy = 0, px = 0, py = 0;
            for (int s = 0; s < HW_MESH_COLS; s++) {
                uint16_t a = (uint16_t)((twist + (uint32_t)s * 64u) & 1023u);
                int rad = rad_base + ((int)g_hw_mesh[r][s] * (8 + r)) / 255;
                int x = cx + ((gfx_cos10(a) * rad) >> 12);
                int y = cy + ((gfx_sin10(a) * rad) >> 12);
                if (s == 0) { fx = x; fy = y; }
                else gfx_draw_line(fb, px, py, x, y, rc, true);
                px = x; py = y;
            }
            gfx_draw_line(fb, px, py, fx, fy, rc, true);
        }
    } else if (viz_opt == 7u) {
        /* 7: Phosphor Waterfall Spectrogram */
        for (int r = 0; r < HW_MESH_ROWS - 1; r++) memcpy(g_hw_mesh[r], g_hw_mesh[r + 1], HW_MESH_COLS);
        for (int c = 0; c < HW_MESH_COLS; c++) g_hw_mesh[HW_MESH_ROWS - 1][c] = apply_gain(f->bands[c], ctx->master_gain);
        int cw = VIZ_DISP_WIDTH / HW_MESH_COLS;
        int rh = (HW_ROAD_Y - 38) / HW_MESH_ROWS;
        for (int r = 0; r < HW_MESH_ROWS; r++) {
            int y = 38 + r * rh;
            uint8_t depth = (uint8_t)(70u + (uint32_t)r * 16u);
            for (int c = 0; c < HW_MESH_COLS; c++) {
                uint8_t v = g_hw_mesh[r][c];
                if (v < 12u) continue;
                int bh = 2 + ((int)v * (rh - 2)) / 255;
                uint16_t wc = rgb565_scale(col, (uint8_t)(((uint32_t)depth * (80u + v)) >> 8));
                gfx_fill_rect(fb, c * cw + 1, y + (rh - bh) / 2, cw - 2, bh, wc);
            }
        }
    } else {
        /* 8: Liquid Mesh — 3D wireframe water rippled by falling audio-triggered droplets */
        uint8_t max_b = 0, max_i = 0;
        for (uint8_t i = 0; i < 16u; i++) {
            uint8_t v = apply_gain(f->bands[i], ctx->master_gain);
            if (v > max_b) { max_b = v; max_i = i; }
        }
        if (g_hw_drop_cd > 0u) g_hw_drop_cd--;
        if (g_hw_drop_cd == 0u) {
            g_hw_drop_cd = (max_b > 70u) ? 9u : 22u;
            for (int d = 0; d < HW_MAX_DROPS; d++) {
                if (g_hw_drops[d].amp == 0u) {
                    g_hw_drops[d].gx = (int8_t)((max_b > 70u) ? max_i : (hw_hash(ctx->frame_num + (uint32_t)d) % HW_MESH_COLS));
                    g_hw_drops[d].gz = (int8_t)(2 + (hw_hash(ctx->frame_num * 3u + (uint32_t)d) % (HW_MESH_ROWS - 4)));
                    g_hw_drops[d].age = -12;
                    g_hw_drops[d].amp = (uint8_t)(12u + (max_b >> 3));
                    break;
                }
            }
        }
        for (int d = 0; d < HW_MAX_DROPS; d++) {
            if (g_hw_drops[d].amp == 0u) continue;
            g_hw_drops[d].age++;
            if (g_hw_drops[d].age > 96) g_hw_drops[d].amp = 0u;
        }
        int px[HW_MESH_ROWS][HW_MESH_COLS], py[HW_MESH_ROWS][HW_MESH_COLS];
        for (int r = 0; r < HW_MESH_ROWS; r++) {
            int z = 24 - r;
            int base_y = 104 + (r * (HW_ROAD_Y - 104)) / (HW_MESH_ROWS - 1);
            int span = (112 * 24) / z;
            for (int c = 0; c < HW_MESH_COLS; c++) {
                int nx = (c * 2 - (HW_MESH_COLS - 1));
                px[r][c] = 120 + (nx * span) / 15;
                int elev = 0;
                for (int d = 0; d < HW_MAX_DROPS; d++) {
                    if (g_hw_drops[d].amp == 0u || g_hw_drops[d].age <= 0) continue;
                    int dc = c - g_hw_drops[d].gx, dr = r - g_hw_drops[d].gz;
                    int dist = hw_isqrt((dc * dc + dr * dr) * 16); /* Q2 grid distance */
                    int front = g_hw_drops[d].age;
                    int diff = dist - front;
                    if (diff < -18 || diff > 18) continue;
                    int decay = (96 - g_hw_drops[d].age) * (18 - (diff < 0 ? -diff : diff));
                    uint16_t ang = (uint16_t)((diff * 44) & 1023u);
                    elev += (((gfx_sin10(ang) * (int)g_hw_drops[d].amp) >> 12) * decay) / 1728;
                }
                py[r][c] = base_y - elev;
            }
        }
        for (int r = 0; r < HW_MESH_ROWS; r++) {
            uint16_t rc = rgb565_scale(col, (uint8_t)(52u + (uint32_t)r * 17u));
            for (int c = 0; c < HW_MESH_COLS - 1; c++) gfx_draw_line(fb, px[r][c], py[r][c], px[r][c + 1], py[r][c + 1], rc, true);
        }
        for (int c = 0; c < HW_MESH_COLS; c += 2) {
            uint16_t cc = rgb565_scale(dim, 120u);
            for (int r = 0; r < HW_MESH_ROWS - 1; r++) gfx_draw_line(fb, px[r][c], py[r][c], px[r + 1][c], py[r + 1][c], cc, false);
        }
        /* Falling droplets & impact splash rings */
        for (int d = 0; d < HW_MAX_DROPS; d++) {
            if (g_hw_drops[d].amp == 0u) continue;
            int sx = px[g_hw_drops[d].gz][g_hw_drops[d].gx];
            int sy = py[g_hw_drops[d].gz][g_hw_drops[d].gx];
            if (g_hw_drops[d].age < 0) {
                int dy = sy + g_hw_drops[d].age * 5;
                gfx_vline(fb, sx, dy - 7, dy, col);
            } else if (g_hw_drops[d].age < 14) {
                gfx_draw_circle(fb, sx, sy, 2 + g_hw_drops[d].age, col, true);
            }
        }
    }
}

static void hw_draw_landscape(uint16_t *fb, uint8_t land_opt, uint32_t dist_px, uint32_t frame,
                              uint8_t e_land, uint8_t opacity, uint16_t col, uint16_t dim) {
    if (land_opt == 0u) return;
    int lift = (int)(e_land >> 5);
    bool opaque_fill = (opacity > 96u);
    uint16_t fill_dark = rgb565(8, 14, 18);

    if (land_opt == 1u) {
        /* Diversified 2-layer mountains: classic peak, flat-top mesa, observatory peak */
        for (int d = 0; d < 2; d++) {
            int sp = (d == 0) ? 88 : 66;
            int off = (int)((dist_px * (uint32_t)(d == 0 ? 5u : 9u)) >> 4);
            int start = (off / sp) - 1;
            uint16_t lc = (d == 0) ? dim : col;
            for (int idx = start; idx < start + 6; idx++) {
                int x = idx * sp - off;
                int top = (d == 0 ? 104 : 128) + (int)(hw_hash((uint32_t)(idx + d * 30 + 1000)) % 26u) - lift;
                int kind = hw_wrap(idx + d, 3);
                int xl = x - sp / 4, xr = x + (sp * 6) / 5;
                if (kind == 1) {
                    /* Flat-top mesa plateau with horizontal strata */
                    int ml = x + sp / 6, mr = x + (sp * 5) / 6;
                    if (opaque_fill) gfx_fill_rect(fb, ml, top + 8, mr - ml, HW_ROAD_Y - (top + 8), fill_dark);
                    gfx_draw_line(fb, xl, HW_ROAD_Y, ml, top + 8, lc, false);
                    gfx_hline(fb, ml, mr, top + 8, lc);
                    gfx_draw_line(fb, mr, top + 8, xr, HW_ROAD_Y, lc, false);
                    for (int r = 1; r <= 3; r++) {
                        int ry = top + 8 + ((HW_ROAD_Y - (top + 8)) * r) / 4;
                        gfx_hline(fb, ml - r * 3, mr + r * 3, ry, rgb565_scale(lc, 110));
                    }
                } else {
                    int pkx = x + (sp * 3) / 5;
                    if (opaque_fill) hw_fill_tri_down(fb, pkx, top, xl, xr, HW_ROAD_Y, fill_dark);
                    gfx_draw_line(fb, xl, HW_ROAD_Y, pkx, top, lc, false);
                    gfx_draw_line(fb, pkx, top, xr, HW_ROAD_Y, lc, false);
                    gfx_draw_line(fb, pkx, top, pkx + 6, HW_ROAD_Y, dim, false);
                    if (kind == 2 && d == 0) {
                        gfx_draw_circle(fb, pkx, top, 5, col, false);
                    }
                    for (int r = 1; r <= 3; r++) {
                        int ry = top + ((HW_ROAD_Y - top) * r) / 4;
                        int lx = pkx + ((xl - pkx) * r) / 4;
                        int rx = pkx + ((xr - pkx) * r) / 4;
                        gfx_hline(fb, lx, rx, ry, rgb565_scale(lc, 110));
                    }
                }
            }
        }
    } else if (land_opt == 2u) {
        /* Diversified city skyline: Art Deco spire, X-truss tower, twin skybridge, saucer needle */
        for (int d = 0; d < 2; d++) {
            int sp = 26;
            int off = (int)((dist_px * (uint32_t)(d == 0 ? 5u : 10u)) >> 4);
            int start = (off / sp) - 1;
            uint16_t lc = (d == 0) ? dim : col;
            for (int idx = start; idx < start + 13; idx++) {
                int x = idx * sp - off;
                int h = 26 + (int)(hw_hash((uint32_t)(idx + d * 140 + 2000)) % 56u) + (lift >> 1);
                int y = HW_ROAD_Y - h;
                int kind = hw_wrap(idx + d * 2, 4);
                if (kind == 3) {
                    /* Observation saucer needle */
                    int cx = x + 11;
                    if (opaque_fill) gfx_fill_rect(fb, cx - 3, y + 6, 6, h - 6, fill_dark);
                    gfx_draw_rect(fb, cx - 3, y + 6, 6, h - 6, lc);
                    gfx_draw_rect(fb, cx - 9, y + 3, 18, 5, lc);
                    gfx_vline(fb, cx, y - 10, y + 3, col);
                } else if (kind == 2) {
                    /* Twin towers + skybridge */
                    if (opaque_fill) {
                        gfx_fill_rect(fb, x, y + 4, 9, h - 4, fill_dark);
                        gfx_fill_rect(fb, x + 13, y, 9, h, fill_dark);
                    }
                    gfx_draw_rect(fb, x, y + 4, 9, h - 4, lc);
                    gfx_draw_rect(fb, x + 13, y, 9, h, lc);
                    gfx_fill_rect(fb, x + 9, y + (h >> 1), 4, 4, lc);
                } else {
                    if (opaque_fill) gfx_fill_rect(fb, x, y, 21, h, fill_dark);
                    gfx_draw_rect(fb, x, y, 21, h, lc);
                    if (kind == 0) gfx_vline(fb, x + 10, y - 10, y, lc);
                    if (kind == 1) {
                        gfx_draw_line(fb, x, y, x + 21, y + 18, dim, false);
                        gfx_draw_line(fb, x + 21, y, x, y + 18, dim, false);
                    }
                    for (int wy = y + 5; wy < HW_ROAD_Y - 4; wy += 7) {
                        for (int wx = x + 4; wx < x + 18; wx += 6) {
                            if ((hw_hash((uint32_t)(idx * 31 + wy + wx)) & 3u) != 0u) {
                                gfx_fill_rect(fb, wx, wy, 2, 3, dim);
                            }
                        }
                    }
                }
            }
        }
    } else if (land_opt == 3u) {
        /* Upgraded Beach & Ocean: sailboats, sea-stack lighthouse, layered curling waves & shore */
        int sp = 110, off = (int)((dist_px * 4u) >> 4);
        int start = (off / sp) - 1;
        for (int idx = start; idx < start + 4; idx++) {
            int sx = idx * sp - off + 20;
            if ((idx & 1) == 0) {
                /* Sailboat */
                int by = 132 + ((gfx_sin10((uint16_t)((frame * 14u + (uint32_t)idx * 90u) & 1023u)) * 2) >> 12);
                gfx_hline(fb, sx - 7, sx + 7, by, dim);
                gfx_draw_line(fb, sx, by, sx, by - 14, col, false);
                gfx_draw_line(fb, sx, by - 14, sx + 7, by - 2, col, false);
            } else {
                /* Sea stack + lighthouse */
                if (opaque_fill) hw_fill_tri_down(fb, sx, 128, sx - 20, sx + 20, HW_ROAD_Y, fill_dark);
                gfx_draw_line(fb, sx - 20, HW_ROAD_Y, sx, 128, dim, false);
                gfx_draw_line(fb, sx, 128, sx + 20, HW_ROAD_Y, dim, false);
                gfx_draw_rect(fb, sx - 3, 116, 6, 12, col);
                gfx_draw_line(fb, sx, 114, sx + 28, 108, dim, true);
                gfx_draw_line(fb, sx, 114, sx + 28, 120, dim, true);
            }
        }
        for (int r = 0; r < 5; r++) {
            int ry = 138 + r * 9 - (lift >> 2);
            uint16_t wc = rgb565_scale(col, (uint8_t)(100u + r * 30u));
            int px = 0, py = ry;
            for (int x = 0; x <= VIZ_DISP_WIDTH; x += 12) {
                uint16_t a = (uint16_t)(((x + (int)dist_px * (1 + (r >> 1))) * 5 + (int)frame * 9 + r * 90) & 1023u);
                int y = ry - ((gfx_sin10(a) * (3 + r)) >> 12);
                if (opaque_fill && x < VIZ_DISP_WIDTH) gfx_fill_rect(fb, x, y, 12, HW_ROAD_Y - y, fill_dark);
                if (x > 0) gfx_draw_line(fb, px, py, x, y, wc, false);
                px = x; py = y;
            }
        }
        gfx_hline(fb, 0, VIZ_DISP_WIDTH - 1, HW_ROAD_Y - 5, col);
    } else if (land_opt == 4u) {
        /* Upgraded Psychedelic terrain + scrolling geometric landmarks (arch / ziggurat / mesa) */
        int sp = 110, off = (int)((dist_px * 6u) >> 4);
        int start = (off / sp) - 1;
        for (int idx = start; idx < start + 4; idx++) {
            int lx = idx * sp - off + 40;
            int kind = hw_wrap(idx, 3);
            if (kind == 0) {
                gfx_draw_diamond(fb, lx, 124 - lift, 12, 12, col, true);
                gfx_draw_circle(fb, lx, 152, 24, dim, false);
            } else if (kind == 1) {
                for (int t = 0; t < 4; t++) {
                    int hw = 24 - t * 4, ty = HW_ROAD_Y - (t + 1) * 12;
                    if (opaque_fill) gfx_fill_rect(fb, lx - hw, ty, hw * 2, 12, fill_dark);
                    gfx_draw_rect(fb, lx - hw, ty, hw * 2, 12, dim);
                }
                gfx_draw_diamond(fb, lx, 122 - lift, 8, 10, col, true);
            } else {
                gfx_draw_rect(fb, lx - 6, 134, 12, HW_ROAD_Y - 134, dim);
                gfx_draw_circle(fb, lx, 128 - (lift >> 1), 16, col, true);
            }
        }
        for (int r = 0; r < 6; r++) {
            int base_y = 128 + (r * (HW_ROAD_Y - 128)) / 5;
            uint16_t wc = rgb565_scale(col, (uint8_t)(95u + r * 28u));
            int px = 0, py = base_y;
            for (int x = 0; x <= VIZ_DISP_WIDTH; x += 12) {
                uint16_t a1 = (uint16_t)(((x + (int)dist_px) * 5 + r * 48 + (int)frame * 5) & 1023u);
                uint16_t a2 = (uint16_t)(((x + (int)dist_px) * 3 + r * 72) & 1023u);
                int elev = ((gfx_sin10(a1) * (14 + lift)) + (gfx_cos10(a2) * 8)) >> 12;
                int y = base_y + (elev * (6 - r)) / 6;
                if (x > 0) gfx_draw_line(fb, px, py, x, y, wc, false);
                px = x; py = y;
            }
        }
    } else if (land_opt == 5u) {
        /* 5: Cloud Sea — billowing overlapping cloud banks */
        for (int d = 0; d < 2; d++) {
            int sp = (d == 0) ? 46 : 36;
            int off = (int)((dist_px * (uint32_t)(d == 0 ? 4u : 8u)) >> 4);
            int start = (off / sp) - 1;
            uint16_t lc = (d == 0) ? dim : col;
            int by = (d == 0) ? 144 : 164;
            for (int idx = start; idx < start + 9; idx++) {
                int cx = idx * sp - off;
                int r = 18 + (int)(hw_hash((uint32_t)(idx + d * 40 + 500)) % 14u) + (lift >> 1);
                int cy = by - (int)(hw_hash((uint32_t)(idx + d * 70 + 600)) % 14u);
                if (opaque_fill) gfx_fill_circle(fb, cx, cy, r, fill_dark);
                gfx_draw_circle(fb, cx, cy, r, lc, d == 1);
            }
            if (opaque_fill) gfx_fill_rect(fb, 0, by + 4, VIZ_DISP_WIDTH, HW_ROAD_Y - (by + 4), fill_dark);
        }
    } else if (land_opt == 6u) {
        /* 6: Giant Robots slowly walking across the horizon */
        for (int d = 0; d < 2; d++) {
            int sp = (d == 0) ? 98 : 82;
            int off = (int)((dist_px * (uint32_t)(d == 0 ? 3u : 6u)) >> 4);
            int start = (off / sp) - 1;
            uint16_t lc = (d == 0) ? dim : col;
            for (int idx = start; idx < start + 5; idx++) {
                int x = idx * sp - off + 24;
                int h = (d == 0 ? 52 : 70) + (int)(hw_hash((uint32_t)(idx + d * 60 + 700)) % 28u);
                int st = (gfx_sin10((uint16_t)((frame * 3u + (uint32_t)idx * 180u) & 1023u)) * 11) >> 12;
                int hip_y = HW_ROAD_Y - (h >> 1);
                int top_y = HW_ROAD_Y - h;
                if (opaque_fill) gfx_fill_rect(fb, x - 14, top_y + 12, 28, (h >> 1) - 12, fill_dark);
                /* Slow lumbering legs */
                gfx_draw_line(fb, x - 7, hip_y, x - 9 + st, HW_ROAD_Y, lc, false);
                gfx_draw_line(fb, x + 7, hip_y, x + 9 - st, HW_ROAD_Y, lc, false);
                /* Massive torso, arms, head & glowing eye slit */
                gfx_draw_rect(fb, x - 15, top_y + 12, 30, (h >> 1) - 12, lc);
                gfx_draw_line(fb, x - 16, top_y + 16, x - 20 - (st >> 1), hip_y + 8, dim, false);
                gfx_draw_line(fb, x + 16, top_y + 16, x + 20 + (st >> 1), hip_y + 8, dim, false);
                gfx_draw_rect(fb, x - 8, top_y, 16, 12, lc);
                gfx_hline(fb, x - 5, x + 5, top_y + 5, col);
            }
        }
    } else if (land_opt == 7u) {
        /* 7: Very large simple faces slowly changing expressions */
        int sp = 104, off = (int)((dist_px * 4u) >> 4);
        int start = (off / sp) - 1;
        for (int idx = start; idx < start + 4; idx++) {
            int x = idx * sp - off + 44;
            int r = 34 + (int)(hw_hash((uint32_t)(idx + 770)) % 14u) + (lift >> 1);
            int cy = HW_ROAD_Y - (r >> 1) - 8;
            if (opaque_fill) gfx_fill_circle(fb, x, cy, r, fill_dark);
            gfx_draw_circle(fb, x, cy, r, col, false);
            int expr = hw_wrap((int)(frame >> 7) + idx, 4);
            int ex = r / 3, ey = cy - r / 5;
            if (expr == 3) {
                gfx_hline(fb, x - ex - 4, x - ex + 4, ey, col);
                gfx_hline(fb, x + ex - 4, x + ex + 4, ey, col);
            } else {
                gfx_draw_circle(fb, x - ex, ey, expr == 1 ? 5 : 3, col, false);
                if (expr == 2) gfx_hline(fb, x + ex - 4, x + ex + 4, ey, col);
                else gfx_draw_circle(fb, x + ex, ey, expr == 1 ? 5 : 3, col, false);
            }
            int my = cy + r / 3;
            if (expr == 1) gfx_draw_circle(fb, x, my, 6, col, false);
            else if (expr == 3) gfx_hline(fb, x - 8, x + 8, my, dim);
            else {
                gfx_draw_line(fb, x - 11, my - 2, x, my + 5, col, false);
                gfx_draw_line(fb, x, my + 5, x + 11, my - 2, col, false);
            }
        }
    } else {
        /* 8: Large blobs repeatedly splitting and merging */
        int sp = 108, off = (int)((dist_px * 5u) >> 4);
        int start = (off / sp) - 1;
        for (int idx = start; idx < start + 4; idx++) {
            int cx = idx * sp - off + 42;
            int cy = 136 - (int)(hw_hash((uint32_t)(idx + 810)) % 22u);
            int sep = ((gfx_sin10((uint16_t)((frame * 6u + (uint32_t)idx * 220u) & 1023u)) + 4096) * 26) >> 13;
            int r = 18 + (lift >> 1) - (sep >> 3);
            if (opaque_fill) {
                gfx_fill_circle(fb, cx - sep, cy, r, fill_dark);
                gfx_fill_circle(fb, cx + sep, cy, r, fill_dark);
            }
            gfx_draw_circle(fb, cx - sep, cy, r, col, true);
            gfx_draw_circle(fb, cx + sep, cy, r, col, true);
            gfx_draw_circle(fb, cx - sep, cy, r >> 1, dim, false);
            gfx_draw_circle(fb, cx + sep, cy, r >> 1, dim, false);
            if (sep < 20) {
                gfx_hline(fb, cx - sep, cx + sep, cy - (r >> 1), dim);
                gfx_hline(fb, cx - sep, cx + sep, cy + (r >> 1), dim);
            }
        }
    }
}

static void hw_draw_road(uint16_t *fb, uint32_t dist_px, uint16_t col, uint16_t dim, uint16_t main_col) {
    gfx_fill_rect(fb, 0, HW_ROAD_Y, VIZ_DISP_WIDTH, VIZ_DISP_HEIGHT - HW_ROAD_Y, rgb565(7, 12, 16));
    gfx_hline(fb, 0, VIZ_DISP_WIDTH - 1, HW_ROAD_Y, col);
    gfx_hline(fb, 0, VIZ_DISP_WIDTH - 1, HW_ROAD_Y + 3, dim);
    int off = hw_wrap((int)dist_px, 32);
    for (int x = -32; x < VIZ_DISP_WIDTH + 96; x += 32) {
        gfx_draw_line(fb, x - off, HW_ROAD_Y, x - off - 64, VIZ_DISP_HEIGHT - 1, rgb565_scale(dim, 110), false);
    }
    static const uint8_t k_rows[4] = { 193, 203, 217, 234 };
    for (int i = 0; i < 4; i++) gfx_hline(fb, 0, VIZ_DISP_WIDTH - 1, k_rows[i], rgb565_scale(dim, 90));
    int doff = hw_wrap((int)((dist_px * 3u) >> 1), 64);
    for (int x = -64; x < VIZ_DISP_WIDTH + 64; x += 64) {
        gfx_hline(fb, x - doff, x - doff + 28, 219, rgb565_scale(main_col, 140));
    }
}

static void hw_draw_background(uint16_t *fb, uint8_t bg_opt, uint32_t dist_px, uint32_t frame,
                               uint8_t e_bg, uint16_t col, uint16_t dim) {
    if (bg_opt == 0u) return;
    /* 2x denser spacing matching updated fmviz */
    int sp = (bg_opt == 1u) ? 42 : (bg_opt == 5u ? 34 : ((bg_opt == 8u || bg_opt == 9u) ? 62 : 38));
    int off = (int)((dist_px * 4u) / 3u);
    int start = (off / sp) - 1;
    int sway = ((gfx_sin10((uint16_t)((frame * 12u) & 1023u)) * 3) >> 12) + (int)(e_bg >> 5);

    for (int idx = start; idx < start + 10; idx++) {
        int x = idx * sp - off + (int)(hw_hash((uint32_t)(idx + 3000)) % 10u);
        int y = HW_ROAD_Y;
        if (bg_opt == 1u) {
            /* 6 tree species: palm, evergreen, oak, willow, saguaro cactus, cypress */
            int kind = hw_wrap(idx, 6);
            if (kind == 0) {
                int lean = (idx & 1) ? 1 : -1;
                gfx_draw_line(fb, x - 2, y, x + 5 * lean + sway, y - 42, col, true);
                gfx_draw_line(fb, x + 2, y, x + 8 * lean + sway, y - 42, col, true);
                int tx = x + 6 * lean + sway, ty = y - 42;
                gfx_draw_line(fb, tx, ty, tx - 20, ty - 5, col, true);
                gfx_draw_line(fb, tx, ty, tx - 16, ty + 6, col, true);
                gfx_draw_line(fb, tx, ty, tx + 20, ty - 5, col, true);
                gfx_draw_line(fb, tx, ty, tx + 16, ty + 6, col, true);
                gfx_draw_line(fb, tx, ty, tx + 4 * lean, ty - 13, col, true);
            } else if (kind == 1) {
                gfx_vline(fb, x, y - 16, y, dim);
                for (int t = 0; t < 4; t++) {
                    int ty = y - 14 - t * 9, w = 14 - t * 3;
                    gfx_draw_line(fb, x - w + (sway >> 1), ty, x + (sway >> 1), ty - 12, col, true);
                    gfx_draw_line(fb, x + (sway >> 1), ty - 12, x + w + (sway >> 1), ty, col, true);
                    gfx_hline(fb, x - w + (sway >> 1), x + w + (sway >> 1), ty, dim);
                }
            } else if (kind == 2) {
                gfx_draw_line(fb, x - 2, y, x - 2, y - 22, col, false);
                gfx_draw_line(fb, x + 2, y, x + 2, y - 22, col, false);
                gfx_draw_circle(fb, x + sway, y - 33, 12, col, true);
                gfx_draw_circle(fb, x - 8 + sway, y - 29, 7, dim, false);
                gfx_draw_circle(fb, x + 8 + sway, y - 29, 7, dim, false);
            } else if (kind == 3) {
                /* Weeping willow */
                gfx_vline(fb, x, y - 28, y, col);
                gfx_draw_circle(fb, x + sway, y - 34, 13, col, true);
                for (int v = -2; v <= 2; v++) gfx_vline(fb, x + sway + v * 5, y - 30, y - 10, dim);
            } else if (kind == 4) {
                /* Saguaro cactus */
                gfx_draw_rect(fb, x - 3, y - 36, 6, 36, col);
                gfx_draw_rect(fb, x - 11, y - 28, 8, 4, col);
                gfx_vline(fb, x - 11, y - 34, y - 24, col);
                gfx_draw_rect(fb, x + 3, y - 24, 8, 4, col);
                gfx_vline(fb, x + 11, y - 32, y - 20, col);
            } else {
                /* Tall cypress */
                gfx_vline(fb, x, y - 10, y, dim);
                gfx_draw_line(fb, x - 6, y - 8, x + (sway >> 1), y - 48, col, true);
                gfx_draw_line(fb, x + 6, y - 8, x + (sway >> 1), y - 48, col, true);
                gfx_hline(fb, x - 6, x + 6, y - 8, dim);
            }
        } else if (bg_opt == 2u) {
            /* Street life: dancer, worker, boombox listener, saxophonist */
            int g = (gfx_sin10((uint16_t)((frame * 24u + (uint32_t)idx * 120u) & 1023u)) * 4) >> 12;
            int kind = hw_wrap(idx, 4);
            gfx_draw_circle(fb, x + g, y - 28, 4, col, true);
            gfx_draw_line(fb, x + g, y - 24, x, y - 12, col, true);
            gfx_draw_line(fb, x, y - 12, x - 6 - g, y, col, true);
            gfx_draw_line(fb, x, y - 12, x + 6 + g, y, col, true);
            gfx_draw_line(fb, x, y - 21, x - 9, y - 25 + g, col, true);
            gfx_draw_line(fb, x, y - 21, x + 9, y - 19 - g, col, true);
            if (kind == 1) {
                /* Boombox on shoulder */
                gfx_draw_rect(fb, x + 4, y - 34, 12, 7, col);
            } else if (kind == 2) {
                /* Saxophone + floating note */
                gfx_draw_line(fb, x + 4, y - 24, x + 11, y - 17, dim, true);
                int age = hw_wrap((int)frame + idx * 11, 22);
                gfx_fill_circle(fb, x + 12, y - 24 - age, 1, dim);
            } else if (kind == 3) {
                /* Traffic cone */
                gfx_draw_line(fb, x + 11, y, x + 15, y - 9, dim, false);
                gfx_draw_line(fb, x + 15, y - 9, x + 19, y, dim, false);
            }
        } else if (bg_opt == 3u) {
            int kind = hw_wrap(idx, 5);
            if (kind == 3) {
                /* Long-legged crane */
                gfx_draw_circle(fb, x, y - 20, 5, col, true);
                gfx_draw_line(fb, x - 2, y - 15, x - 3, y, col, false);
                gfx_draw_line(fb, x + 2, y - 15, x + 3, y, col, false);
                gfx_draw_line(fb, x + 4, y - 22, x + 8, y - 34, col, true);
                gfx_draw_line(fb, x + 8, y - 34, x + 14, y - 32, dim, false);
            } else {
                int wag = (gfx_sin10((uint16_t)((frame * 28u + (uint32_t)idx * 90u) & 1023u)) * 3) >> 12;
                gfx_draw_rect(fb, x - 12, y - 18, 22, 9, col);
                gfx_draw_line(fb, x + 9, y - 18, x + 14, y - 24, col, true);
                gfx_draw_line(fb, x - 10, y - 9, x - 11, y, col, false);
                gfx_draw_line(fb, x + 8, y - 9, x + 9, y, col, false);
                gfx_draw_line(fb, x - 12, y - 15, x - 18, y - 19 + wag, dim, false);
                if (kind == 0) {
                    gfx_draw_line(fb, x + 12, y - 24, x + 9, y - 33, col, true);
                    gfx_draw_line(fb, x + 9, y - 29, x + 5, y - 32, dim, false);
                } else if (kind == 4) {
                    /* Grizzly bear hump */
                    gfx_draw_circle(fb, x - 2, y - 18, 7, dim, false);
                }
            }
        } else if (bg_opt == 4u) {
            int r = 10 + (int)(e_bg >> 5), cy = y - 24, kind = hw_wrap(idx, 4);
            if (kind == 0) {
                gfx_draw_diamond(fb, x, cy, r, r, col, true);
                gfx_draw_circle(fb, x, cy, r >> 1, dim, false);
            } else if (kind == 1) {
                /* Starburst */
                for (int s = 0; s < 6; s++) {
                    uint16_t a = (uint16_t)((s * 170 + (int)frame * 4) & 1023u);
                    gfx_draw_line(fb, x, cy, x + ((gfx_cos10(a) * r) >> 12), cy + ((gfx_sin10(a) * r) >> 12), col, true);
                }
            } else if (kind == 2) {
                /* Atomic orbital */
                gfx_fill_circle(fb, x, cy, 2, col);
                gfx_draw_circle(fb, x, cy, r, dim, false);
                gfx_draw_line(fb, x - r, cy - (r >> 1), x + r, cy + (r >> 1), col, false);
                gfx_draw_line(fb, x - r, cy + (r >> 1), x + r, cy - (r >> 1), col, false);
            } else {
                gfx_draw_circle(fb, x, cy, r, col, true);
                gfx_draw_rect(fb, x - (r >> 1), cy - (r >> 1), r, r, dim);
            }
        } else if (bg_opt == 5u) {
            /* 5: Singing Choir (back & front singing characters + floating musical notes) */
            int belt = (e_bg >> 5) + (((gfx_sin10((uint16_t)((frame * 22u + (uint32_t)idx * 130u) & 1023u)) + 4096) * 3) >> 13);
            int sw = (gfx_sin10((uint16_t)((frame * 16u + (uint32_t)idx * 90u) & 1023u)) * 2) >> 12;
            /* Back singer */
            gfx_fill_circle(fb, x - 8 + sw, y - 17, 7, rgb565(6, 10, 14));
            gfx_draw_circle(fb, x - 8 + sw, y - 17, 7, dim, false);
            /* Front singer */
            int sx = x + 6 + sw, sy = y - 11 - (belt >> 1);
            gfx_fill_circle(fb, sx, sy, 9, rgb565(6, 10, 14));
            gfx_draw_circle(fb, sx, sy, 9, col, true);
            gfx_put_pixel(fb, sx - 3, sy - 2, col);
            gfx_put_pixel(fb, sx + 3, sy - 2, col);
            gfx_draw_circle(fb, sx, sy + 2, 2 + (belt > 4 ? 1 : 0), col, false);
            gfx_draw_line(fb, sx - 9, sy + 1, sx - 13, sy - 3 - (belt & 3), col, false);
            gfx_draw_line(fb, sx + 9, sy + 1, sx + 13, sy - 3 + (belt & 3), col, false);
            /* Floating eighth note */
            if ((idx & 1) != 0) {
                int age = hw_wrap((int)frame + idx * 13, 30);
                int nx = sx + 4, ny = sy - 11 - age;
                gfx_fill_circle(fb, nx, ny, 2, dim);
                gfx_vline(fb, nx + 2, ny - 6, ny, dim);
                gfx_draw_line(fb, nx + 2, ny - 6, nx + 5, ny - 4, dim, false);
            }
        } else if (bg_opt == 6u) {
            /* 6: Flocks of flapping birds */
            int by = y - 34 - (int)(hw_hash((uint32_t)(idx + 3200)) % 46u);
            for (int b = 0; b < 4; b++) {
                int bx = x + (b - 1) * 10;
                int bby = by + (b & 1) * 7;
                int fl = ((frame + (uint32_t)(idx + b * 3)) & 8u) ? -3 : 3;
                gfx_draw_line(fb, bx - 5, bby + fl, bx, bby, (b & 1) ? col : dim, false);
                gfx_draw_line(fb, bx, bby, bx + 5, bby + fl, (b & 1) ? col : dim, false);
            }
        } else if (bg_opt == 7u) {
            /* 7: Lots of hopping bunnies */
            int hop = ((gfx_sin10((uint16_t)((frame * 26u + (uint32_t)idx * 170u) & 1023u)) + 4096) * (10 + (int)(e_bg >> 5))) >> 13;
            int by = y - hop;
            gfx_fill_circle(fb, x, by - 5, 5, rgb565(6, 10, 14));
            gfx_draw_circle(fb, x, by - 5, 5, col, true);
            gfx_draw_circle(fb, x + 5, by - 8, 3, col, true);
            gfx_vline(fb, x + 4, by - 16, by - 10, col);
            gfx_vline(fb, x + 6, by - 15, by - 10, dim);
            gfx_draw_circle(fb, x - 6, by - 5, 2, dim, false);
        } else if (bg_opt == 8u) {
            /* 8: Mixed traffic (trucks, cars, scooters) */
            int kind = hw_wrap(idx, 3);
            if (kind == 0) {
                gfx_draw_rect(fb, x - 18, y - 20, 24, 15, col);
                gfx_draw_rect(fb, x + 6, y - 14, 10, 9, col);
                gfx_draw_circle(fb, x - 11, y - 4, 4, dim, false);
                gfx_draw_circle(fb, x + 10, y - 4, 4, dim, false);
            } else if (kind == 1) {
                gfx_draw_rect(fb, x - 14, y - 12, 28, 8, col);
                gfx_draw_rect(fb, x - 7, y - 18, 14, 6, dim);
                gfx_draw_circle(fb, x - 8, y - 3, 3, col, false);
                gfx_draw_circle(fb, x + 8, y - 3, 3, col, false);
            } else {
                gfx_draw_circle(fb, x - 7, y - 4, 4, col, false);
                gfx_draw_circle(fb, x + 7, y - 4, 4, col, false);
                gfx_draw_line(fb, x - 7, y - 4, x, y - 12, col, false);
                gfx_draw_line(fb, x, y - 12, x + 7, y - 4, col, false);
                gfx_draw_circle(fb, x, y - 20, 3, dim, false);
            }
        } else {
            /* 9: Two figures tossing a glowing ball back and forth */
            int lx = x - 16, rx = x + 16;
            gfx_draw_circle(fb, lx, y - 24, 3, col, false);
            gfx_vline(fb, lx, y - 21, y - 8, col);
            gfx_draw_line(fb, lx, y - 8, lx - 3, y, dim, false);
            gfx_draw_line(fb, lx, y - 8, lx + 3, y, dim, false);
            gfx_draw_circle(fb, rx, y - 24, 3, col, false);
            gfx_vline(fb, rx, y - 21, y - 8, col);
            gfx_draw_line(fb, rx, y - 8, rx - 3, y, dim, false);
            gfx_draw_line(fb, rx, y - 8, rx + 3, y, dim, false);
            uint32_t cyc = (frame + (uint32_t)idx * 17u) % 64u;
            int u = (cyc < 32u) ? (int)cyc : (int)(64u - cyc); /* 0..32 */
            int bx = lx + u;
            int arc = ((u * (32 - u)) * (26 + (int)(e_bg >> 4))) / 256;
            gfx_fill_circle(fb, bx, y - 20 - arc, 3, col);
        }
    }
}

static void hw_draw_main_char(uint16_t *fb, uint8_t main_opt, uint32_t dist_px, uint32_t frame,
                              uint8_t e_main, bool act_on, uint16_t col, uint16_t dim) {
    if (main_opt == 0u) return;
    int bounce = -((int)(e_main >> 5)) + ((gfx_sin10((uint16_t)((frame * 22u) & 1023u)) * 2) >> 12);
    int cx = 100, by = 212 + bounce; /* Left-of-center (0.42W) matching fmviz */
    uint16_t body_fill = rgb565(6, 10, 14);

    if (main_opt == 1u) {
        /* 1: 80s Muscle Car (special action: nitro flames) */
        if (act_on) {
            int fl = 22 + (int)((frame * 5u) & 15u);
            gfx_draw_line(fb, cx - 54, by - 11, cx - 54 - fl, by - 9, col, true);
            gfx_draw_line(fb, cx - 54, by - 7, cx - 54 - fl, by - 9, dim, true);
        }
        gfx_fill_rect(fb, cx - 54, by - 22, 108, 16, body_fill);
        gfx_draw_line(fb, cx - 54, by - 12, cx - 48, by - 22, col, true);
        gfx_draw_line(fb, cx - 48, by - 22, cx - 32, by - 25, col, true);
        gfx_draw_line(fb, cx - 32, by - 25, cx - 18, by - 37, col, true);
        gfx_draw_line(fb, cx - 18, by - 37, cx + 12, by - 37, col, true);
        gfx_draw_line(fb, cx + 12, by - 37, cx + 28, by - 25, col, true);
        gfx_draw_line(fb, cx + 28, by - 25, cx + 52, by - 20, col, true);
        gfx_draw_line(fb, cx + 52, by - 20, cx + 55, by - 12, col, true);
        gfx_draw_line(fb, cx + 55, by - 12, cx + 52, by - 6, col, true);
        gfx_hline(fb, cx - 54, cx + 52, by - 6, col);
        gfx_hline(fb, cx - 52, cx + 52, by - 14, dim);
        int beam = 24 + (int)(e_main >> 4);
        gfx_draw_line(fb, cx + 55, by - 17, cx + 55 + beam, by - 24, dim, true);
        gfx_draw_line(fb, cx + 55, by - 12, cx + 55 + beam, by - 7, dim, true);
        int wx[2] = { cx - 35, cx + 35 };
        for (int w = 0; w < 2; w++) {
            gfx_fill_circle(fb, wx[w], by - 6, 9, body_fill);
            gfx_draw_circle(fb, wx[w], by - 6, 9, col, true);
            gfx_draw_circle(fb, wx[w], by - 6, 5, dim, false);
            uint16_t a = (uint16_t)((dist_px * 18u) & 1023u);
            int sx = (gfx_cos10(a) * 6) >> 12, sy = (gfx_sin10(a) * 6) >> 12;
            gfx_draw_line(fb, wx[w] - sx, by - 6 - sy, wx[w] + sx, by - 6 + sy, col, false);
        }
    } else if (main_opt == 2u) {
        /* 2: Side-profile Walking Groover */
        int st = (gfx_sin10((uint16_t)((frame * 26u) & 1023u)) * 13) >> 12;
        int lf = (gfx_cos10((uint16_t)((frame * 26u) & 1023u)) * 5) >> 12;
        gfx_draw_line(fb, cx, by - 26, cx - (st >> 1), by - 13, dim, false);
        gfx_draw_line(fb, cx - (st >> 1), by - 13, cx - st, by - (lf < 0 ? -lf : 0), dim, false);
        gfx_draw_line(fb, cx, by - 26, cx + (st >> 1), by - 13, col, true);
        gfx_draw_line(fb, cx + (st >> 1), by - 13, cx + st, by - (lf > 0 ? lf : 0), col, true);
        gfx_draw_rect(fb, cx - 6, by - 48, 12, 22, col);
        gfx_draw_circle(fb, cx + 1, by - 56, 7, col, true);
        gfx_draw_line(fb, cx, by - 44, cx + st, by - 32, dim, false);
        gfx_draw_line(fb, cx, by - 44, cx - st, by - 30, col, true);
    } else if (main_opt == 3u) {
        /* 3: Cowboy on Galloping Horse */
        int st = (gfx_sin10((uint16_t)((frame * 30u) & 1023u)) * 11) >> 12;
        gfx_draw_rect(fb, cx - 26, by - 34, 42, 14, col);
        gfx_draw_line(fb, cx + 14, by - 34, cx + 26, by - 50, col, true);
        gfx_draw_line(fb, cx + 26, by - 50, cx + 36, by - 43, col, true);
        gfx_draw_line(fb, cx + 36, by - 43, cx + 25, by - 38, col, true);
        gfx_draw_line(fb, cx - 26, by - 30, cx - 38, by - 19, dim, false);
        gfx_draw_line(fb, cx - 20, by - 20, cx - 22 + st, by, col, true);
        gfx_draw_line(fb, cx - 12, by - 20, cx - 12 - st, by, dim, false);
        gfx_draw_line(fb, cx + 8, by - 20, cx + 10 + st, by, col, true);
        gfx_draw_line(fb, cx + 14, by - 20, cx + 14 - st, by, dim, false);
        gfx_draw_rect(fb, cx - 4, by - 50, 10, 16, col);
        gfx_draw_circle(fb, cx + 2, by - 56, 5, col, true);
        gfx_hline(fb, cx - 9, cx + 13, by - 60, col);
        gfx_draw_rect(fb, cx - 3, by - 66, 9, 6, col);
    } else if (main_opt == 4u) {
        /* 4: KZP-style Motorbike */
        int wx[2] = { cx - 28, cx + 28 };
        for (int w = 0; w < 2; w++) {
            gfx_fill_circle(fb, wx[w], by - 11, 11, body_fill);
            gfx_draw_circle(fb, wx[w], by - 11, 11, col, true);
            gfx_draw_circle(fb, wx[w], by - 11, 7, dim, false);
            uint16_t a = (uint16_t)((dist_px * 22u) & 1023u);
            int sx = (gfx_cos10(a) * 8) >> 12, sy = (gfx_sin10(a) * 8) >> 12;
            gfx_draw_line(fb, wx[w] - sx, by - 11 - sy, wx[w] + sx, by - 11 + sy, col, false);
        }
        gfx_draw_line(fb, cx - 28, by - 11, cx - 10, by - 28, col, true);
        gfx_draw_line(fb, cx - 10, by - 28, cx + 14, by - 28, col, true);
        gfx_draw_line(fb, cx + 28, by - 11, cx + 16, by - 40, col, true);
        gfx_draw_rect(fb, cx + 14, by - 36, 12, 10, col);
        gfx_draw_line(fb, cx - 10, by - 28, cx - 4, by - 46, col, true);
        gfx_draw_circle(fb, cx - 2, by - 52, 6, col, true);
        gfx_draw_line(fb, cx - 2, by - 42, cx + 15, by - 38, col, true);
    } else if (main_opt == 5u) {
        /* 5: Dirt Bike with wheelie & rear dirt roost */
        int wlift = act_on ? (14 + (int)(e_main >> 5)) : 0;
        for (int r = 0; r < (wlift ? 4 : 2); r++) {
            int rx = cx - 40 - hw_wrap((int)frame * 4 + r * 13, 36);
            gfx_draw_line(fb, rx, by - 2 - r * 3, rx + 7, by - 4 - r * 3, dim, false);
        }
        int rx = cx - 26, ry = by - 11;
        int fx = cx + 28, fy = by - 11 - wlift;
        int wx[2] = { rx, fx }, wy[2] = { ry, fy };
        for (int w = 0; w < 2; w++) {
            gfx_fill_circle(fb, wx[w], wy[w], 11, body_fill);
            gfx_draw_circle(fb, wx[w], wy[w], 11, col, true);
            gfx_draw_circle(fb, wx[w], wy[w], 7, dim, false);
            uint16_t a = (uint16_t)((dist_px * 24u) & 1023u);
            int sx = (gfx_cos10(a) * 9) >> 12, sy = (gfx_sin10(a) * 9) >> 12;
            gfx_draw_line(fb, wx[w] - sx, wy[w] - sy, wx[w] + sx, wy[w] + sy, col, false);
        }
        gfx_draw_line(fb, rx, ry, cx - 4, by - 29 - (wlift >> 1), col, true);
        gfx_draw_line(fb, cx - 4, by - 29 - (wlift >> 1), cx + 14, by - 36 - wlift, col, true);
        gfx_draw_line(fb, fx, fy, cx + 16, by - 44 - wlift, col, true);
        gfx_draw_line(fb, cx + 16, by - 32 - wlift, fx + 8, fy - 14, dim, false);
        gfx_draw_line(fb, cx - 6, by - 30 - (wlift >> 1), cx + 2, by - 48 - (wlift * 3 >> 2), col, true);
        gfx_draw_circle(fb, cx + 4, by - 54 - (wlift * 3 >> 2), 6, col, true);
        gfx_hline(fb, cx + 4, cx + 13, by - 57 - (wlift * 3 >> 2), col);
        gfx_draw_line(fb, cx + 4, by - 44 - (wlift * 3 >> 2), cx + 16, by - 44 - wlift, col, true);
    } else if (main_opt == 6u) {
        /* 6: Penny-Farthing (special action: tumble forward & scramble back up) */
        bool spill = act_on;
        int bx = cx + 8, bwy = by - 20;
        gfx_fill_circle(fb, bx, bwy, 20, body_fill);
        gfx_draw_circle(fb, bx, bwy, 20, col, true);
        gfx_fill_circle(fb, cx - 22, by - 6, 6, body_fill);
        gfx_draw_circle(fb, cx - 22, by - 6, 6, dim, false);
        uint16_t a = (uint16_t)((dist_px * 16u) & 1023u);
        gfx_draw_line(fb, bx - ((gfx_cos10(a) * 18) >> 12), bwy - ((gfx_sin10(a) * 18) >> 12),
                          bx + ((gfx_cos10(a) * 18) >> 12), bwy + ((gfx_sin10(a) * 18) >> 12), dim, false);
        gfx_draw_line(fb, bx, bwy, bx, by - 44, col, true);
        gfx_draw_line(fb, bx, by - 42, cx - 22, by - 6, col, true);
        if (spill) {
            /* Rider tumbled forward onto road + popped top hat + dizzy star */
            gfx_draw_line(fb, cx + 24, by - 6, cx + 42, by - 10, col, true);
            gfx_draw_circle(fb, cx + 46, by - 12, 5, col, true);
            gfx_draw_rect(fb, cx + 48, by - 28, 7, 8, dim);
            gfx_put_pixel(fb, cx + 46 + ((int)(frame & 7u) - 3), by - 24, col);
        } else {
            gfx_draw_rect(fb, cx - 2, by - 58, 9, 16, col);
            gfx_draw_circle(fb, cx + 2, by - 64, 5, col, true);
            gfx_hline(fb, cx - 5, cx + 9, by - 69, col);
            gfx_draw_rect(fb, cx - 2, by - 77, 7, 8, col); /* Top hat */
            gfx_draw_line(fb, cx + 5, by - 54, bx + 6, by - 44, col, true);
        }
    } else if (main_opt == 7u) {
        /* 7: Cloud Rider (special action: lightning bolt striking underneath cloud!) */
        bool strike = act_on;
        int hy = by - 24 + ((gfx_sin10((uint16_t)((frame * 14u) & 1023u)) * 4) >> 12);
        if (strike) {
            gfx_draw_line(fb, cx, hy + 6, cx - 7, hy + 16, col, true);
            gfx_draw_line(fb, cx - 7, hy + 16, cx + 5, hy + 20, col, true);
            gfx_draw_line(fb, cx + 5, hy + 20, cx - 4, by + 4, col, true);
            gfx_hline(fb, cx - 12, cx + 4, by + 4, dim);
        }
        gfx_fill_circle(fb, cx - 14, hy, 9, body_fill);
        gfx_fill_circle(fb, cx, hy - 4, 11, body_fill);
        gfx_fill_circle(fb, cx + 14, hy, 9, body_fill);
        gfx_draw_circle(fb, cx - 14, hy, 9, col, true);
        gfx_draw_circle(fb, cx, hy - 4, 11, col, true);
        gfx_draw_circle(fb, cx + 14, hy, 9, col, true);
        gfx_hline(fb, cx - 22, cx + 22, hy + 6, col);
        /* Woman floating atop cloud with flowing hair */
        gfx_draw_rect(fb, cx - 5, hy - 30, 10, 16, col);
        gfx_draw_circle(fb, cx, hy - 36, 5, col, true);
        gfx_draw_line(fb, cx - 4, hy - 37, cx - 20, hy - 32, dim, true);
        gfx_draw_line(fb, cx - 5, hy - 26, cx - 14, strike ? hy - 38 : hy - 22, col, true);
        gfx_draw_line(fb, cx + 5, hy - 26, cx + 14, strike ? hy - 38 : hy - 22, col, true);
    } else if (main_opt == 8u) {
        /* 8: Capybara (special action: sits back & happily rubs its belly!) */
        bool rub = act_on;
        if (rub) {
            int rw = (gfx_sin10((uint16_t)((frame * 48u) & 1023u)) * 4) >> 12;
            gfx_fill_circle(fb, cx, by - 22, 16, body_fill);
            gfx_draw_circle(fb, cx, by - 22, 16, col, true);
            gfx_draw_rect(fb, cx - 6, by - 46, 18, 12, col); /* boxy head */
            gfx_draw_line(fb, cx + 4, by - 26, cx - 4 + rw, by - 20, col, true);
            gfx_draw_line(fb, cx + 8, by - 22, cx + 1 - rw, by - 16, dim, true);
            gfx_put_pixel(fb, cx + 12, by - 50 - (rw > 0 ? rw : -rw), col);
        } else {
            int st = (gfx_sin10((uint16_t)((frame * 26u) & 1023u)) * 5) >> 12;
            gfx_fill_rect(fb, cx - 22, by - 28, 42, 16, body_fill);
            gfx_draw_rect(fb, cx - 22, by - 28, 42, 16, col);
            gfx_draw_rect(fb, cx + 16, by - 32, 14, 12, col);
            gfx_put_pixel(fb, cx + 24, by - 28, col);
            gfx_draw_line(fb, cx - 16, by - 12, cx - 16 + st, by, col, true);
            gfx_draw_line(fb, cx - 8, by - 12, cx - 8 - st, by, dim, false);
            gfx_draw_line(fb, cx + 10, by - 12, cx + 10 - st, by, col, true);
            gfx_draw_line(fb, cx + 16, by - 12, cx + 16 + st, by, dim, false);
        }
    } else {
        /* 9: Retro Robot (special action: upside-down spinning breakdance!) */
        bool dance = act_on;
        if (dance) {
            int sp = (gfx_cos10((uint16_t)((frame * 36u) & 1023u)) * 22) >> 12;
            gfx_draw_rect(fb, cx - 6, by - 12, 12, 10, col); /* planted head */
            gfx_draw_rect(fb, cx - 9, by - 32, 18, 20, col); /* inverted torso */
            gfx_draw_line(fb, cx - 9, by - 18, cx - 18, by, dim, false);
            gfx_draw_line(fb, cx - 4, by - 32, cx - sp, by - 48, col, true);
            gfx_draw_line(fb, cx + 4, by - 32, cx + sp, by - 44, col, true);
            gfx_hline(fb, cx - 20, cx + 20, by + 2, dim);
        } else {
            int st = (gfx_sin10((uint16_t)((frame * 24u) & 1023u)) * 8) >> 12;
            gfx_draw_line(fb, cx - 5, by - 20, cx - 5 + st, by, col, true);
            gfx_draw_line(fb, cx + 5, by - 20, cx + 5 - st, by, dim, false);
            gfx_fill_rect(fb, cx - 10, by - 44, 20, 24, body_fill);
            gfx_draw_rect(fb, cx - 10, by - 44, 20, 24, col);
            gfx_draw_rect(fb, cx - 7, by - 58, 14, 12, col);
            gfx_hline(fb, cx - 4, cx + 4, by - 52, col);
            gfx_vline(fb, cx, by - 65, by - 58, dim);
            gfx_draw_line(fb, cx - 10, by - 40, cx - 16 - (st >> 1), by - 26, col, true);
            gfx_draw_line(fb, cx + 10, by - 40, cx + 16 + (st >> 1), by - 26, col, true);
        }
    }
}

static void scene_horizon_render(uint16_t *fb, const viz_frame_t *f, const viz_scene_ctx_t *ctx) {
    uint8_t main_opt = (uint8_t)(((uint16_t)f->params[0] * 10u) >> 8); /* 0=None, 1..9 */
    uint8_t bg_opt   = (uint8_t)(((uint16_t)f->params[1] * 10u) >> 8); /* 0=None, 1..9 */
    uint8_t land_opt = (uint8_t)(((uint16_t)f->params[2] * 9u) >> 8);  /* 0=None, 1..8 */
    uint8_t sky_opt  = (uint8_t)(((uint16_t)f->params[3] * 9u) >> 8);  /* 0=None, 1..8 */
    uint8_t viz_opt  = (uint8_t)(((uint16_t)f->params[4] * 9u) >> 8);  /* 0=None, 1..8 */
    uint16_t speed   = (uint16_t)(32u + (((uint16_t)f->params[5] * 160u) >> 8)); /* 25%..175%, smooth per-frame scroll */
    uint8_t opacity  = f->params[6];
    const hw_theme_t *th = hw_get_theme(f->params[7]);

    if (f->flags & VIZ_FLAG_LFO_DRIFT) {
        speed = (uint16_t)(speed + ((ctx->lfo_phase * 20u) >> 8));
    }
    g_hw_dist += speed;
    uint32_t dist_px = g_hw_dist >> 8;

    /* Frequency-split layer energy from the 16 FFT bands */
    uint8_t e_sky  = hw_band_avg(f, ctx, 0, 2);
    uint8_t e_land = hw_band_avg(f, ctx, 3, 5);
    uint8_t e_bg   = hw_band_avg(f, ctx, 6, 9);
    uint8_t e_main = hw_band_avg(f, ctx, 10, 15);
    if (f->flags & VIZ_FLAG_BEAT_PUNCH) {
        uint16_t boost = f->beat_pulse >> 2;
        e_main = (e_main + boost > 255u) ? 255u : (uint8_t)(e_main + boost);
    }

    /* Blend theme phosphor colors with active Vizard palette so BOTH K8 Theme and ALGORITHM work */
    uint16_t sky_col  = (f->palette_id == 0u) ? hw_phosphor_rgb565(th->c_sky)  : viz_palette_sample(f->palette_id, 148);
    uint16_t viz_col  = (f->palette_id == 0u) ? hw_phosphor_rgb565(th->c_viz)  : viz_palette_sample(f->palette_id, 232);
    uint16_t land_col = (f->palette_id == 0u) ? hw_phosphor_rgb565(th->c_land) : viz_palette_sample(f->palette_id, 184);
    uint16_t bg_col   = (f->palette_id == 0u) ? hw_phosphor_rgb565(th->c_bg)   : viz_palette_sample(f->palette_id, 212);
    uint16_t main_col = (f->palette_id == 0u) ? hw_phosphor_rgb565(th->c_main) : viz_palette_sample(f->palette_id, 250);

    /* Special action scheduler: fires ~1s after picking a character, every ~4s, or on big beat drops */
    if (main_opt != g_hw_last_main) {
        g_hw_last_main = main_opt;
        g_hw_act_t = 0;
        g_hw_act_cd = 60;
    }
    if (g_hw_act_t > 0u) {
        g_hw_act_t--;
        if (g_hw_act_t == 0u) g_hw_act_cd = 180;
    } else if (main_opt > 0u) {
        if (g_hw_act_cd > 0u) g_hw_act_cd--;
        if (g_hw_act_cd == 0u || (f->beat_pulse > 175u && g_hw_act_cd < 90u)) {
            g_hw_act_t = 96; /* ~1.6s at 60fps */
        }
    }

    hw_draw_backdrop(fb, th);
    hw_draw_sky(fb, sky_opt, dist_px, ctx->frame_num, e_sky, sky_col, rgb565_scale(sky_col, 115));
    hw_draw_visualizer(fb, viz_opt, f, ctx, viz_col, rgb565_scale(viz_col, 130));
    hw_draw_landscape(fb, land_opt, dist_px, ctx->frame_num, e_land, opacity, land_col, rgb565_scale(land_col, 120));
    if (main_opt || bg_opt || land_opt) {
        hw_draw_road(fb, dist_px, land_col, rgb565_scale(land_col, 110), main_col);
    }
    hw_draw_background(fb, bg_opt, dist_px, ctx->frame_num, e_bg, bg_col, rgb565_scale(bg_col, 125));
    hw_draw_main_char(fb, main_opt, dist_px, ctx->frame_num, e_main, g_hw_act_t > 0u, main_col, rgb565_scale(main_col, 135));
    hw_draw_precipitation(fb, sky_opt, ctx->frame_num, sky_col, rgb565_scale(sky_col, 125));

    if (f->flags & VIZ_FLAG_FX_TRAILS) {
        for (int y = 1; y < VIZ_DISP_HEIGHT; y += 3) {
            uint16_t *row = fb + y * VIZ_DISP_WIDTH;
            for (int x = 0; x < VIZ_DISP_WIDTH; x++) row[x] = rgb565_scale(row[x], 200u);
        }
    }
}

const viz_scene_t g_scene_horizon = {
    .name = "HORIZON WORLD",
    .param_labels = { "MAIN", "BG", "LAND", "SKY", "VIZ", "SPEED", "OPAC", "THEME" },
    .init = scene_horizon_init,
    .render = scene_horizon_render
};
