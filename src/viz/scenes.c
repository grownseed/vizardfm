#include "scene.h"
#include "gfx.h"
#include "palettes.h"
#include <string.h>

/* Helper: scale a 0..255 audio energy value by master_gain (0..255 -> 0..200%) */
static inline uint8_t apply_gain(uint8_t val, uint8_t master_gain) {
    uint32_t v = ((uint32_t)val * (uint32_t)master_gain) >> 7;
    return (v > 255u) ? 255u : (uint8_t)v;
}

static inline uint8_t effective_energy(const viz_frame_t *f, const viz_scene_ctx_t *ctx) {
    uint8_t base = apply_gain(f->rms, ctx->master_gain);
    if (f->flags & VIZ_FLAG_BEAT_PUNCH) {
        uint16_t punch = (uint16_t)base + ((uint16_t)f->beat_pulse >> 1);
        return (punch > 255u) ? 255u : (uint8_t)punch;
    }
    return base;
}

/* ============================================================================
 * Scene 0: Critter & Guitari EYESY / ETC style
 * Procedural audio-reactive shapes with frame-buffer zoom/rotation trails
 * ============================================================================ */
static void scene_eyesy_init(void) {}

static void scene_eyesy_render(uint16_t *fb, const viz_frame_t *f, const viz_scene_ctx_t *ctx) {
    uint8_t trail_decay = (f->flags & VIZ_FLAG_FX_TRAILS) ? (uint8_t)(175u + (f->params[3] >> 2)) : 40u;
    if (f->flags & VIZ_FLAG_FX_TRAILS) {
        gfx_zoom_feedback(fb, NULL, (uint8_t)(24u + (f->params[4] >> 1)), trail_decay);
    } else {
        gfx_fade(fb, 48u);
    }

    int count = 3 + (f->params[0] >> 5); /* 3..10 procedural shapes */
    int base_radius = 18 + (f->params[1] >> 2);
    uint8_t spin_speed = (uint8_t)(1u + (f->params[2] >> 4));
    uint8_t energy = effective_energy(f, ctx);
    uint16_t base_angle = (uint16_t)((ctx->frame_num * spin_speed) & 1023u);
    if (f->flags & VIZ_FLAG_LFO_DRIFT) {
        base_angle = (uint16_t)((base_angle + (ctx->lfo_phase << 2)) & 1023u);
    }

    int cx = VIZ_DISP_WIDTH / 2;
    int cy = VIZ_DISP_HEIGHT / 2;
    int prev_x = cx, prev_y = cy;

    for (int i = 0; i < count; i++) {
        uint8_t band = apply_gain(f->bands[(i * 16) / count], ctx->master_gain);
        uint16_t a = (uint16_t)((base_angle + (i * 1024) / count) & 1023u);
        int orbit = 28 + ((base_radius * (128 + band)) >> 8);
        int px = cx + ((gfx_cos10(a) * orbit) >> 12);
        int py = cy + ((gfx_sin10(a) * orbit) >> 12);
        int r  = 6 + ((band * (16 + (f->params[5] >> 3))) >> 8);
        uint8_t pal_idx = (uint8_t)((i * 28 + band + (f->params[6] >> 1)) & 0xFFu);
        uint16_t col = viz_palette_sample(f->palette_id, pal_idx);

        /* Procedural shape morph by params[7]: circles / polygons / starburst lines */
        if (f->params[7] < 85u) {
            gfx_draw_circle(fb, px, py, r, col, true);
            if (f->beat_pulse > 110u) {
                gfx_fill_circle(fb, px, py, r >> 1, viz_palette_sample(f->palette_id, 240));
            }
        } else if (f->params[7] < 170u) {
            gfx_draw_diamond(fb, px, py, r, r + (energy >> 4), col, true);
        } else {
            gfx_draw_rect(fb, px - r, py - r, r * 2, r * 2, col);
        }

        if (i > 0) {
            gfx_draw_line(fb, prev_x, prev_y, px, py, rgb565_scale(col, 190), true);
        }
        prev_x = px;
        prev_y = py;
    }
    /* Close geometric ring */
    if (count > 2) {
        uint16_t col = viz_palette_sample(f->palette_id, (uint8_t)(180 + (energy >> 2)));
        int orbit0 = 28 + ((base_radius * (128 + apply_gain(f->bands[0], ctx->master_gain))) >> 8);
        int x0 = cx + ((gfx_cos10(base_angle) * orbit0) >> 12);
        int y0 = cy + ((gfx_sin10(base_angle) * orbit0) >> 12);
        gfx_draw_line(fb, prev_x, prev_y, x0, y0, col, true);
    }
}

/* ============================================================================
 * Scene 1: Tektronix P31 / Amber Phosphor X-Y Oscilloscope
 * Lissajous traces with persistence decay and subtle graticule
 * ============================================================================ */
static void scene_scope_init(void) {}

static void scene_scope_render(uint16_t *fb, const viz_frame_t *f, const viz_scene_ctx_t *ctx) {
    /* Phosphor persistence decay */
    uint8_t persist = (f->flags & VIZ_FLAG_FX_TRAILS) ? (uint8_t)(195u + (f->params[3] >> 3)) : 140u;
    gfx_fade(fb, persist);

    /* Subtle CRT graticule */
    uint16_t grat = rgb565_scale(viz_palette_sample(f->palette_id, 64), 72);
    for (int i = 24; i < 240; i += 24) {
        for (int p = 0; p < 240; p += 6) {
            gfx_put_pixel(fb, i, p, grat);
            gfx_put_pixel(fb, p, i, grat);
        }
    }
    /* Center crosshair tick marks */
    for (int t = 0; t < 240; t += 8) {
        gfx_hline(fb, 118, 122, t, grat);
        gfx_vline(fb, t, 118, 122, grat);
    }

    int freq_x = 1 + (f->params[0] >> 5);   /* 1..8 */
    int freq_y = 1 + (f->params[1] >> 5);   /* 1..8 */
    uint16_t phase_off = (uint16_t)((f->params[2] << 2) + (ctx->frame_num * (2u + (f->params[4] >> 5))));
    if (f->flags & VIZ_FLAG_LFO_DRIFT) {
        phase_off = (uint16_t)(phase_off + (ctx->lfo_phase << 2));
    }

    uint8_t energy = effective_energy(f, ctx);
    int amp = 36 + ((energy * 76) >> 8);
    if (amp > 108) amp = 108;

    uint8_t mod_amt = f->params[5];
    uint16_t beam_core = viz_palette_sample(f->palette_id, 245);
    uint16_t beam_glow = rgb565_scale(viz_palette_sample(f->palette_id, 175), 140);

    int prev_x = 120, prev_y = 120;
    const int steps = 160;
    for (int s = 0; s <= steps; s++) {
        uint16_t t = (uint16_t)((s * 1024) / steps);
        uint8_t b_lo = apply_gain(f->bands[s & 7], ctx->master_gain);
        uint8_t b_hi = apply_gain(f->bands[8 + (s & 7)], ctx->master_gain);

        uint16_t ax = (uint16_t)((t * freq_x + phase_off + ((b_lo * mod_amt) >> 8)) & 1023u);
        uint16_t ay = (uint16_t)((t * freq_y + ((b_hi * mod_amt) >> 8)) & 1023u);

        int x = 120 + ((gfx_sin10(ax) * amp) >> 12);
        int y = 120 + ((gfx_sin10(ay) * amp) >> 12);

        if (s > 0) {
            gfx_draw_line(fb, prev_x, prev_y, x, y, beam_core, true);
            /* Phosphor bloom halo */
            gfx_put_pixel_add(fb, x + 1, y, beam_glow);
            gfx_put_pixel_add(fb, x - 1, y, beam_glow);
            gfx_put_pixel_add(fb, x, y + 1, beam_glow);
            gfx_put_pixel_add(fb, x, y - 1, beam_glow);
        }
        prev_x = x;
        prev_y = y;
    }
}

/* ============================================================================
 * Scene 2: Atari Video Music (C240)
 * Symmetrical pulsing concentric diamonds/rings driven by frequency bands
 * ============================================================================ */
static void scene_atari_init(void) {}

static void scene_atari_render(uint16_t *fb, const viz_frame_t *f, const viz_scene_ctx_t *ctx) {
    if (f->flags & VIZ_FLAG_FX_TRAILS) {
        gfx_fade(fb, (uint8_t)(160u + (f->params[3] >> 2)));
    } else {
        gfx_clear(fb, viz_palette_sample(f->palette_id, 0));
    }

    int cx = 120, cy = 120;
    int aspect_x = 64 + (f->params[0] >> 1); /* Horizontal contour factor */
    int aspect_y = 64 + (f->params[1] >> 1); /* Vertical contour factor */
    int rings = 6 + (f->params[2] >> 5);     /* 6..13 concentric shells */
    uint8_t pulse_shift = (uint8_t)((ctx->frame_num * (1u + (f->params[4] >> 6))) & 255u);
    uint8_t energy = effective_energy(f, ctx);

    /* Four-quadrant satellite diamonds (classic C240 "Solid/Hole/Ring" feel) */
    int sat_off = 32 + ((energy * 48) >> 8);
    uint16_t sat_col = viz_palette_sample(f->palette_id, (uint8_t)(128 + (pulse_shift >> 1)));
    int sat_r = 10 + (apply_gain(f->bands[12], ctx->master_gain) >> 3);
    gfx_draw_diamond(fb, cx - sat_off, cy - sat_off, sat_r, sat_r, sat_col, true);
    gfx_draw_diamond(fb, cx + sat_off, cy - sat_off, sat_r, sat_r, sat_col, true);
    gfx_draw_diamond(fb, cx - sat_off, cy + sat_off, sat_r, sat_r, sat_col, true);
    gfx_draw_diamond(fb, cx + sat_off, cy + sat_off, sat_r, sat_r, sat_col, true);

    for (int i = 0; i < rings; i++) {
        uint8_t band = apply_gain(f->bands[(i * 16) / rings], ctx->master_gain);
        int base_r = 8 + i * (104 / rings);
        int rx = ((base_r + (band >> 3)) * aspect_x) >> 7;
        int ry = ((base_r + (band >> 3)) * aspect_y) >> 7;
        if (f->flags & VIZ_FLAG_BEAT_PUNCH) {
            rx += f->beat_pulse >> 4;
            ry += f->beat_pulse >> 4;
        }
        uint8_t color_idx = (uint8_t)((i * 22 + pulse_shift + (band >> 1)) & 0xFFu);
        uint16_t col = viz_palette_sample(f->palette_id, color_idx);

        /* Alternate diamonds and crisp octagons/circles depending on params[5] */
        if ((i & 1) == 0 || f->params[5] < 128u) {
            gfx_draw_diamond(fb, cx, cy, rx, ry, col, false);
            if (f->params[6] > 96u) {
                gfx_draw_diamond(fb, cx, cy, rx - 1, ry - 1, col, true);
            }
        } else {
            gfx_draw_circle(fb, cx, cy, (rx + ry) >> 1, col, false);
        }
    }
}

/* ============================================================================
 * Scene 3: LZX Videomancer / Rasterizer
 * Integer scanline displacement, color keying/posterization, and feedback loops
 * ============================================================================ */
static void scene_lzx_init(void) {}

static void scene_lzx_render(uint16_t *fb, const viz_frame_t *f, const viz_scene_ctx_t *ctx) {
    uint8_t disp_amt = (uint8_t)(8u + (f->params[0] >> 2));
    uint8_t v_freq   = (uint8_t)(2u + (f->params[1] >> 4));
    uint8_t poster   = (uint8_t)(1u + (f->params[2] >> 5)); /* Posterization bands */
    uint8_t key_thr  = f->params[3];
    uint8_t fb_mix   = (f->flags & VIZ_FLAG_FX_TRAILS) ? (uint8_t)(140u + (f->params[4] >> 2)) : 0u;
    uint16_t scroll  = (uint16_t)(ctx->frame_num * (1u + (f->params[5] >> 5)));
    uint8_t energy   = effective_energy(f, ctx);

    for (int y = 0; y < VIZ_DISP_HEIGHT; y++) {
        uint8_t band = apply_gain(f->bands[(y * 16) / VIZ_DISP_HEIGHT], ctx->master_gain);
        uint16_t wave_a = (uint16_t)((y * v_freq + scroll) & 1023u);
        int shift = (gfx_sin10(wave_a) * (int)(disp_amt + (band >> 2))) >> 12;

        /* Analog horizontal tear on beat punch */
        if ((f->flags & VIZ_FLAG_BEAT_PUNCH) && f->beat_pulse > 140u && ((y >> 3) & 1)) {
            shift += (int)(f->beat_pulse >> 3);
        }

        uint16_t *row = fb + y * VIZ_DISP_WIDTH;
        for (int x = 0; x < VIZ_DISP_WIDTH; x++) {
            int sx = x + shift;
            /* Ramp & folded triangle video synthesizer oscillator */
            int saw = (sx * (2 + (f->params[6] >> 6)) + y + (int)scroll) & 255;
            int tri = (saw < 128) ? (saw << 1) : ((255 - saw) << 1);
            int luma = (tri + band + (energy >> 2)) >> 1;
            if (luma > 255) luma = 255;

            /* Keying / posterization step */
            uint8_t quant = (uint8_t)((luma / (256 / (poster + 2))) * (256 / (poster + 2)));
            if (quant < key_thr >> 2) {
                quant = (uint8_t)(quant >> 1);
            }
            uint16_t col = viz_palette_sample(f->palette_id, quant);
            if (fb_mix) {
                row[x] = rgb565_lerp(col, row[x], fb_mix);
            } else {
                row[x] = col;
            }
        }
    }
}

/* ============================================================================
 * Scene 4: 80s DX7 Telemetry Wireframe
 * 3D-projected carrier/modulator sine waves and ADSR envelope trajectories
 * ============================================================================ */
static void scene_dx7_init(void) {}

static void scene_dx7_render(uint16_t *fb, const viz_frame_t *f, const viz_scene_ctx_t *ctx) {
    if (f->flags & VIZ_FLAG_FX_TRAILS) {
        gfx_fade(fb, (uint8_t)(168u + (f->params[3] >> 3)));
    } else {
        gfx_clear(fb, viz_palette_sample(f->palette_id, 0));
    }

    /* Draw subtle perspective horizon grid + ADSR telemetry box */
    uint16_t grid_col = rgb565_scale(viz_palette_sample(f->palette_id, 72), 96);
    gfx_hline(fb, 12, 228, 178, grid_col);
    for (int gx = -4; gx <= 4; gx++) {
        gfx_draw_line(fb, 120 + gx * 12, 178, 120 + gx * 36, 236, grid_col, false);
    }

    /* FM Synthesis Carrier/Modulator parameters */
    int mod_ratio = 1 + (f->params[0] >> 5); /* 1..8 */
    int mod_index = 16 + f->params[1];       /* Modulation index */
    int tilt_y    = 40 + (f->params[2] >> 2);
    uint16_t phase = (uint16_t)((ctx->frame_num * (3u + (f->params[4] >> 5))) & 1023u);
    uint8_t energy = effective_energy(f, ctx);

    /* Render 7 depth slices of 3D-projected FM carrier/modulator waveforms */
    const int slices = 7;
    const int pts = 40;
    for (int z = slices - 1; z >= 0; z--) {
        uint8_t band = apply_gain(f->bands[(z * 2) & 15], ctx->master_gain);
        int depth_scale = 256 - z * 24;
        int base_y = 148 - z * 12;
        uint16_t col = viz_palette_sample(f->palette_id, (uint8_t)(240 - z * 26));

        int prev_x = 0, prev_y = 0;
        for (int i = 0; i < pts; i++) {
            uint16_t carrier_a = (uint16_t)((i * 26 + phase + z * 40) & 1023u);
            uint16_t mod_a     = (uint16_t)((carrier_a * mod_ratio) & 1023u);
            int16_t  mod_sig   = gfx_sin10(mod_a);
            uint16_t fm_a      = (uint16_t)((carrier_a + ((mod_sig * mod_index) >> 12)) & 1023u);
            int16_t  fm_val    = gfx_sin10(fm_a);

            int wx = ((i - pts / 2) * 5 * depth_scale) >> 8;
            int amp = 12 + ((band * 28 + energy * 8) >> 8);
            int wy = ((fm_val * amp) >> 12) * depth_scale >> 8;

            int sx = 120 + wx;
            int sy = base_y - wy + ((z * tilt_y) >> 6);
            if (i > 0) {
                gfx_draw_line(fb, prev_x, prev_y, sx, sy, col, true);
            }
            prev_x = sx;
            prev_y = sy;
        }
    }

    /* ADSR Envelope Trajectory telemetry plot in bottom HUD band */
    int ax0 = 18, ay_base = 228;
    int attack  = 12 + (f->params[5] >> 3);
    int decay   = 18 + (f->params[6] >> 3);
    int sustain = 10 + ((energy * 26) >> 8);
    int release = 22 + (f->params[7] >> 3);
    int peak_y  = ay_base - 34 - (f->beat_pulse >> 4);
    int sus_y   = ay_base - sustain;

    uint16_t env_col = viz_palette_sample(f->palette_id, 224);
    int x1 = ax0 + attack;
    int x2 = x1 + decay;
    int x3 = x2 + 64;
    int x4 = x3 + release;
    if (x4 > 224) x4 = 224;

    gfx_draw_line(fb, ax0, ay_base, x1, peak_y, env_col, true);
    gfx_draw_line(fb, x1, peak_y, x2, sus_y, env_col, true);
    gfx_draw_line(fb, x2, sus_y, x3, sus_y, env_col, true);
    gfx_draw_line(fb, x3, sus_y, x4, ay_base, env_col, true);
    gfx_draw_text(fb, 18, 184, "FM-OP ADSR", rgb565_scale(env_col, 170), 1);
}

/* ============================================================================
 * Scene 5: Horizon World (Composable 5-Layer Retro-Phosphor Parallax Scene)
 * Every layer supports 0=None + 4 distinct choices mapped cleanly to K1-K8:
 *   K1: Main Character (0=None, 1=Car, 2=Groover, 3=Cowboy, 4=Bike)
 *   K2: Background     (0=None, 1=Trees, 2=Street, 3=Animals, 4=Shapes)
 *   K3: Landscape      (0=None, 1=Mountains, 2=City, 3=Ocean, 4=Psychedelic)
 *   K4: Sky & Weather  (0=None, 1=Sun, 2=Rain/Moon, 3=Space, 4=Fireworks)
 *   K5: Audio Viz      (0=None, 1=Bars, 2=Waveform, 3=3D Spectral Mesh)
 *   K6: Scroll Speed   (25%..200%)
 *   K7: Land Opacity   (0%..100% viz overlap reveal)
 *   K8: Backdrop       (7 retro backdrops: Black..Aurora)
 * ============================================================================ */
#define HW_ROAD_Y 186
#define HW_MESH_ROWS 12
#define HW_MESH_COLS 16

static uint8_t  g_hw_mesh[HW_MESH_ROWS][HW_MESH_COLS];
static uint32_t g_hw_dist = 0; /* Q8 scrolling distance */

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
    g_hw_dist = 0;
}

static void hw_draw_backdrop(uint16_t *fb, uint8_t k8) {
    static const uint16_t k_top[7] = {
        0x0000u, /* Black */
        0x0842u, /* Midnight */
        0x0905u, /* Deep teal */
        0x1168u, /* Blue hour */
        0x30A4u, /* Afterglow */
        0x20E7u, /* Arcade dusk */
        0x0185u  /* Aurora */
    };
    static const uint16_t k_bot[7] = {
        0x0000u,
        0x0842u,
        0x0905u,
        0x0842u,
        0x1883u,
        0x08A3u,
        0x10E5u
    };
    uint8_t idx = (uint8_t)(((uint16_t)k8 * 7u) >> 8);
    if (idx > 6u) idx = 6u;
    uint16_t c0 = k_top[idx], c1 = k_bot[idx];
    if (c0 == c1) {
        gfx_clear(fb, c0);
        return;
    }
    for (int y = 0; y < VIZ_DISP_HEIGHT; y++) {
        uint8_t t = (uint8_t)((y * 255) / (VIZ_DISP_HEIGHT - 1));
        gfx_hline(fb, 0, VIZ_DISP_WIDTH - 1, y, rgb565_lerp(c0, c1, t));
    }
}

static void hw_draw_sky(uint16_t *fb, uint8_t sky_opt, uint32_t dist_px, uint32_t frame,
                        uint8_t e_sky, uint16_t col, uint16_t dim) {
    if (sky_opt == 0u) return;
    int off = (int)((dist_px * 3u) >> 4);
    /* Starfield */
    for (int i = 0; i < 24; i++) {
        int sx = hw_wrap((int)(hw_hash((uint32_t)i + 1u) % 260u) - off, 260) - 10;
        int sy = 14 + (int)(hw_hash((uint32_t)i + 301u) % 112u);
        uint16_t sc = ((frame + (uint32_t)i * 7u) & 16u) ? col : dim;
        gfx_put_pixel(fb, sx, sy, sc);
        if ((i & 7) == 0) {
            gfx_put_pixel(fb, sx + 1, sy, dim);
            gfx_put_pixel(fb, sx - 1, sy, dim);
        }
    }
    int cx = 172;
    int r_boost = (int)(e_sky >> 5);
    if (sky_opt == 1u) {
        /* Striped synthwave sun + clouds */
        int cy = 68, r = 26 + r_boost;
        for (int dy = -r; dy <= r; dy += 3) {
            int dx2 = r * r - dy * dy;
            if (dx2 <= 0) continue;
            int dx = 0;
            while ((dx + 1) * (dx + 1) <= dx2) dx++;
            gfx_hline(fb, cx - dx, cx + dx, cy + dy, col);
            if (dy < 4) gfx_hline(fb, cx - dx, cx + dx, cy + dy + 1, col);
        }
        for (int c = 0; c < 3; c++) {
            int clx = hw_wrap(40 + c * 92 - off, 280) - 20;
            int cly = 44 + (c % 2) * 32;
            gfx_hline(fb, clx - 18, clx + 18, cly, dim);
            gfx_hline(fb, clx - 10, clx + 12, cly - 5, dim);
            gfx_hline(fb, clx - 4, clx + 6, cly - 9, dim);
            gfx_hline(fb, clx - 14, clx + 14, cly + 4, dim);
        }
    } else if (sky_opt == 2u) {
        /* Moon + craters + angled rain */
        int cy = 58, r = 18 + (r_boost >> 1);
        gfx_draw_circle(fb, cx, cy, r, col, true);
        gfx_draw_circle(fb, cx - 6, cy - 4, 4, dim, false);
        gfx_draw_circle(fb, cx + 5, cy + 5, 3, dim, false);
        gfx_draw_circle(fb, cx + 3, cy - 7, 2, dim, false);
        for (int i = 0; i < 30; i++) {
            int rx = hw_wrap((int)(hw_hash((uint32_t)i + 800u) % 240u) - (int)(frame * 2u), 240);
            int ry = hw_wrap((int)(hw_hash((uint32_t)i + 900u) % 180u) + (int)(frame * 6u), 180);
            gfx_draw_line(fb, rx, ry, rx - 3, ry + 8, dim, false);
        }
    } else if (sky_opt == 3u) {
        /* Deep space ringed planet + comet */
        int cy = 64, r = 18 + (r_boost >> 1);
        gfx_draw_circle(fb, cx, cy, r, col, true);
        for (int b = -10; b <= 10; b += 5) {
            gfx_hline(fb, cx - r + 4, cx + r - 4, cy + b, dim);
        }
        gfx_draw_line(fb, cx - r - 18, cy + 10, cx + r + 18, cy - 10, col, true);
        gfx_draw_line(fb, cx - r - 14, cy + 12, cx + r + 14, cy - 8, dim, false);
        int cmx = 240 - (int)((frame * 3u) % 300u);
        gfx_draw_line(fb, cmx, 34, cmx + 28, 26, col, true);
        gfx_fill_circle(fb, cmx, 34, 2, col);
    } else {
        /* Fireworks */
        for (int i = 0; i < 5; i++) {
            uint32_t cyc = (frame + (uint32_t)i * 19u) % 64u;
            int fx = hw_wrap((int)(hw_hash((uint32_t)i + 400u) % 200u) + 20 - off, 220) + 10;
            int fy = 36 + (int)(hw_hash((uint32_t)i + 450u) % 62u);
            int rad = (int)((cyc * (uint32_t)(28 + r_boost * 2)) >> 6);
            int grav = (int)((cyc * cyc) >> 8);
            uint16_t fc = rgb565_scale(col, (uint8_t)(255u - cyc * 3u));
            for (int ray = 0; ray < 12; ray++) {
                uint16_t a = (uint16_t)((ray * 1024) / 12);
                int x0 = fx + ((gfx_cos10(a) * ((rad * 3) >> 2)) >> 12);
                int y0 = fy + ((gfx_sin10(a) * ((rad * 3) >> 2)) >> 12) + grav;
                int x1 = fx + ((gfx_cos10(a) * rad) >> 12);
                int y1 = fy + ((gfx_sin10(a) * rad) >> 12) + grav;
                gfx_draw_line(fb, x0, y0, x1, y1, fc, true);
            }
        }
    }
}

static void hw_draw_visualizer(uint16_t *fb, uint8_t viz_opt, const viz_frame_t *f,
                               const viz_scene_ctx_t *ctx, uint16_t col, uint16_t dim) {
    if (viz_opt == 0u) return;
    if (viz_opt == 1u) {
        /* 16 full-width spectrum bars resting on road horizon */
        int bw = VIZ_DISP_WIDTH / 16;
        for (int i = 0; i < 16; i++) {
            uint8_t v = apply_gain(f->bands[i], ctx->master_gain);
            int h = 2 + ((int)v * 84) / 255;
            int x = i * bw;
            int y = HW_ROAD_Y - h;
            gfx_fill_rect(fb, x + 1, y, bw - 3, h, rgb565_scale(dim, 96));
            gfx_draw_rect(fb, x + 1, y, bw - 3, h, col);
            gfx_hline(fb, x + 1, x + bw - 3, y - 2, col);
        }
    } else if (viz_opt == 2u) {
        /* Oscilloscope waveform across upper half */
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
    } else {
        /* 3D perspective traveling spectral mesh (integer projection) */
        for (int r = 0; r < HW_MESH_ROWS - 1; r++) {
            memcpy(g_hw_mesh[r], g_hw_mesh[r + 1], HW_MESH_COLS);
        }
        for (int c = 0; c < HW_MESH_COLS; c++) {
            g_hw_mesh[HW_MESH_ROWS - 1][c] = apply_gain(f->bands[c], ctx->master_gain);
        }
        int px[HW_MESH_ROWS][HW_MESH_COLS];
        int py[HW_MESH_ROWS][HW_MESH_COLS];
        for (int r = 0; r < HW_MESH_ROWS; r++) {
            int z = 24 - r; /* far=24 .. near=13 */
            int base_y = 104 + (r * (HW_ROAD_Y - 104)) / (HW_MESH_ROWS - 1);
            int span = (112 * 24) / z;
            for (int c = 0; c < HW_MESH_COLS; c++) {
                int nx = (c * 2 - (HW_MESH_COLS - 1)); /* -15..+15 */
                px[r][c] = 120 + (nx * span) / 15;
                int elev = ((int)g_hw_mesh[r][c] * 34) / (255 * z / 14 + 1);
                py[r][c] = base_y - elev;
            }
        }
        for (int r = 0; r < HW_MESH_ROWS; r++) {
            uint16_t rc = rgb565_scale(col, (uint8_t)(48u + (uint32_t)r * 18u));
            for (int c = 0; c < HW_MESH_COLS - 1; c++) {
                gfx_draw_line(fb, px[r][c], py[r][c], px[r][c + 1], py[r][c + 1], rc, true);
            }
        }
        for (int c = 0; c < HW_MESH_COLS; c += 2) {
            uint16_t cc = rgb565_scale(dim, 120u);
            for (int r = 0; r < HW_MESH_ROWS - 1; r++) {
                gfx_draw_line(fb, px[r][c], py[r][c], px[r + 1][c], py[r + 1][c], cc, false);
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
        /* 2-layer wireframe mountains */
        for (int d = 0; d < 2; d++) {
            int sp = (d == 0) ? 92 : 70;
            int off = (int)((dist_px * (uint32_t)(d == 0 ? 5u : 9u)) >> 4);
            int start = (off / sp) - 1;
            uint16_t lc = (d == 0) ? dim : col;
            for (int idx = start; idx < start + 6; idx++) {
                int x = idx * sp - off;
                int top = (d == 0 ? 104 : 128) + (int)(hw_hash((uint32_t)(idx + d * 30 + 1000)) % 26u) - lift;
                int pkx = x + (sp * 3) / 5;
                int xl = x - sp / 4, xr = x + (sp * 6) / 5;
                if (opaque_fill) hw_fill_tri_down(fb, pkx, top, xl, xr, HW_ROAD_Y, fill_dark);
                gfx_draw_line(fb, xl, HW_ROAD_Y, pkx, top, lc, false);
                gfx_draw_line(fb, pkx, top, xr, HW_ROAD_Y, lc, false);
                gfx_draw_line(fb, pkx, top, pkx + 6, HW_ROAD_Y, dim, false);
                for (int r = 1; r <= 3; r++) {
                    int ry = top + ((HW_ROAD_Y - top) * r) / 4;
                    int lx = pkx + ((xl - pkx) * r) / 4;
                    int rx = pkx + ((xr - pkx) * r) / 4;
                    gfx_hline(fb, lx, rx, ry, rgb565_scale(lc, 110));
                }
            }
        }
    } else if (land_opt == 2u) {
        /* Midnight city skyline */
        for (int d = 0; d < 2; d++) {
            int sp = 28;
            int off = (int)((dist_px * (uint32_t)(d == 0 ? 5u : 10u)) >> 4);
            int start = (off / sp) - 1;
            uint16_t lc = (d == 0) ? dim : col;
            for (int idx = start; idx < start + 12; idx++) {
                int x = idx * sp - off;
                int h = 24 + (int)(hw_hash((uint32_t)(idx + d * 140 + 2000)) % 56u) + (lift >> 1);
                int y = HW_ROAD_Y - h;
                if (opaque_fill) gfx_fill_rect(fb, x, y, 22, h, fill_dark);
                gfx_draw_rect(fb, x, y, 22, h, lc);
                if ((idx % 3) == 0) gfx_vline(fb, x + 11, y - 9, y, lc);
                for (int wy = y + 5; wy < HW_ROAD_Y - 4; wy += 7) {
                    for (int wx = x + 4; wx < x + 18; wx += 6) {
                        if ((hw_hash((uint32_t)(idx * 31 + wy + wx)) & 3u) != 0u) {
                            gfx_fill_rect(fb, wx, wy, 2, 3, dim);
                        }
                    }
                }
            }
        }
    } else if (land_opt == 3u) {
        /* Ocean waves & beach */
        int sea_y = 140 - (lift >> 1);
        if (opaque_fill) gfx_fill_rect(fb, 0, sea_y, VIZ_DISP_WIDTH, HW_ROAD_Y - sea_y, fill_dark);
        gfx_hline(fb, 0, VIZ_DISP_WIDTH - 1, sea_y, col);
        for (int r = 0; r < 7; r++) {
            int ry = sea_y + 6 + r * 6;
            uint16_t wc = rgb565_scale(col, (uint8_t)(80u + r * 24u));
            int px = 0, py = ry;
            for (int x = 0; x <= VIZ_DISP_WIDTH; x += 12) {
                uint16_t a = (uint16_t)(((x + (int)dist_px) * 4 + (int)frame * 8 + r * 60) & 1023u);
                int y = ry + ((gfx_sin10(a) * (2 + (r >> 1))) >> 12);
                if (x > 0) gfx_draw_line(fb, px, py, x, y, wc, false);
                px = x; py = y;
            }
        }
    } else {
        /* Psychedelic undulating terrain */
        for (int r = 0; r < 7; r++) {
            int base_y = 118 + (r * (HW_ROAD_Y - 118)) / 6;
            uint16_t wc = rgb565_scale(col, (uint8_t)(90u + r * 24u));
            int px = 0, py = base_y;
            for (int x = 0; x <= VIZ_DISP_WIDTH; x += 12) {
                uint16_t a1 = (uint16_t)(((x + (int)dist_px) * 5 + r * 48 + (int)frame * 5) & 1023u);
                uint16_t a2 = (uint16_t)(((x + (int)dist_px) * 3 + r * 72) & 1023u);
                int elev = ((gfx_sin10(a1) * (16 + lift)) + (gfx_cos10(a2) * 10)) >> 12;
                int y = base_y + (elev * (7 - r)) / 7;
                if (r == 0 && opaque_fill && x < VIZ_DISP_WIDTH) {
                    gfx_fill_rect(fb, x, y, 12, HW_ROAD_Y - y, fill_dark);
                }
                if (x > 0) gfx_draw_line(fb, px, py, x, y, wc, false);
                px = x; py = y;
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
    int sp = (bg_opt == 1u) ? 74 : 62;
    int off = (int)((dist_px * 4u) / 3u);
    int start = (off / sp) - 1;
    int sway = ((gfx_sin10((uint16_t)((frame * 12u) & 1023u)) * 3) >> 12) + (int)(e_bg >> 5);

    for (int idx = start; idx < start + 6; idx++) {
        int x = idx * sp - off + (int)(hw_hash((uint32_t)(idx + 3000)) % 18u);
        int y = HW_ROAD_Y;
        if (bg_opt == 1u) {
            /* Trees: palm / pine / oak + falling leaf */
            int kind = hw_wrap(idx, 4);
            if (kind < 2) {
                /* Palm */
                gfx_draw_line(fb, x - 2, y, x + 4 + sway, y - 44, col, true);
                gfx_draw_line(fb, x + 2, y, x + 7 + sway, y - 44, col, true);
                int tx = x + 6 + sway, ty = y - 44;
                gfx_draw_line(fb, tx, ty, tx - 22, ty - 6, col, true);
                gfx_draw_line(fb, tx, ty, tx - 18, ty + 6, col, true);
                gfx_draw_line(fb, tx, ty, tx + 22, ty - 5, col, true);
                gfx_draw_line(fb, tx, ty, tx + 18, ty + 7, col, true);
                gfx_draw_line(fb, tx, ty, tx + 4, ty - 14, col, true);
            } else if (kind == 2) {
                /* Evergreen */
                gfx_vline(fb, x, y - 16, y, dim);
                for (int t = 0; t < 3; t++) {
                    int ty = y - 16 - t * 11, w = 15 - t * 3;
                    gfx_draw_line(fb, x - w + (sway >> 1), ty, x + (sway >> 1), ty - 14, col, true);
                    gfx_draw_line(fb, x + (sway >> 1), ty - 14, x + w + (sway >> 1), ty, col, true);
                    gfx_hline(fb, x - w + (sway >> 1), x + w + (sway >> 1), ty, dim);
                }
            } else {
                /* Deciduous oak */
                gfx_draw_line(fb, x - 2, y, x - 2, y - 24, col, false);
                gfx_draw_line(fb, x + 2, y, x + 2, y - 24, col, false);
                gfx_draw_circle(fb, x + sway, y - 34, 13, col, true);
                gfx_draw_circle(fb, x - 9 + sway, y - 30, 8, dim, false);
                gfx_draw_circle(fb, x + 9 + sway, y - 30, 8, dim, false);
            }
            int lf = hw_wrap((int)frame + idx * 17, 44);
            gfx_put_pixel(fb, x + sway + ((lf & 7) - 3), y - 44 + lf, dim);
        } else if (bg_opt == 2u) {
            /* Street life (grooving figures + smoker/worker) */
            int g = (gfx_sin10((uint16_t)((frame * 24u + (uint32_t)idx * 120u) & 1023u)) * 4) >> 12;
            gfx_draw_circle(fb, x + g, y - 28, 4, col, true);
            gfx_draw_line(fb, x + g, y - 24, x, y - 12, col, true);
            gfx_draw_line(fb, x, y - 12, x - 6 - g, y, col, true);
            gfx_draw_line(fb, x, y - 12, x + 6 + g, y, col, true);
            gfx_draw_line(fb, x, y - 21, x - 10, y - 26 + g, col, true);
            gfx_draw_line(fb, x, y - 21, x + 10, y - 18 - g, col, true);
            if ((idx & 1) == 0) {
                /* Street cone */
                gfx_draw_line(fb, x + 16, y, x + 21, y - 10, dim, false);
                gfx_draw_line(fb, x + 21, y - 10, x + 26, y, dim, false);
            }
        } else if (bg_opt == 3u) {
            /* Wild animals (stag / cat / bison silhouettes) */
            int wag = (gfx_sin10((uint16_t)((frame * 28u + (uint32_t)idx * 90u) & 1023u)) * 3) >> 12;
            gfx_draw_rect(fb, x - 14, y - 18, 26, 9, col);
            gfx_draw_line(fb, x + 10, y - 18, x + 16, y - 24, col, true);
            gfx_draw_line(fb, x - 12, y - 9, x - 13, y, col, false);
            gfx_draw_line(fb, x - 6, y - 9, x - 5, y, col, false);
            gfx_draw_line(fb, x + 6, y - 9, x + 5, y, col, false);
            gfx_draw_line(fb, x + 11, y - 9, x + 12, y, col, false);
            gfx_draw_line(fb, x - 14, y - 15, x - 21, y - 19 + wag, dim, false);
            if (hw_wrap(idx, 3) == 0) {
                /* Antlers */
                gfx_draw_line(fb, x + 14, y - 24, x + 11, y - 33, col, true);
                gfx_draw_line(fb, x + 11, y - 29, x + 6, y - 32, dim, false);
            } else if (hw_wrap(idx, 3) == 1) {
                /* Whiskers + ears */
                gfx_draw_line(fb, x + 16, y - 23, x + 22, y - 24, dim, false);
                gfx_draw_line(fb, x + 16, y - 21, x + 22, y - 21, dim, false);
            }
        } else {
            /* Morphing geometric shapes */
            int r = 11 + (int)(e_bg >> 5);
            int cy = y - 24;
            if (((frame >> 5) + (uint32_t)idx) & 1u) {
                gfx_draw_diamond(fb, x, cy, r, r, col, true);
                gfx_draw_circle(fb, x, cy, r >> 1, dim, false);
            } else {
                gfx_draw_circle(fb, x, cy, r, col, true);
                gfx_draw_rect(fb, x - (r >> 1), cy - (r >> 1), r, r, dim);
            }
        }
    }
}

static void hw_draw_main_char(uint16_t *fb, uint8_t main_opt, uint32_t dist_px, uint32_t frame,
                              uint8_t e_main, uint16_t col, uint16_t dim) {
    if (main_opt == 0u) return;
    int bounce = -((int)(e_main >> 5)) + ((gfx_sin10((uint16_t)((frame * 22u) & 1023u)) * 2) >> 12);
    int cx = 132, by = 212 + bounce;
    uint16_t body_fill = rgb565(6, 10, 14);

    if (main_opt == 1u) {
        /* 80s Muscle Car */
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
        gfx_draw_line(fb, cx - 2, by - 36, cx, by - 24, dim, false);
        /* Headlight cone */
        int beam = 24 + (int)(e_main >> 4);
        gfx_draw_line(fb, cx + 55, by - 17, cx + 55 + beam, by - 24, dim, true);
        gfx_draw_line(fb, cx + 55, by - 12, cx + 55 + beam, by - 7, dim, true);
        /* Wheels */
        int wx[2] = { cx - 35, cx + 35 };
        for (int w = 0; w < 2; w++) {
            gfx_fill_circle(fb, wx[w], by - 6, 9, body_fill);
            gfx_draw_circle(fb, wx[w], by - 6, 9, col, true);
            gfx_draw_circle(fb, wx[w], by - 6, 5, dim, false);
            uint16_t a = (uint16_t)((dist_px * 18u) & 1023u);
            int sx = (gfx_cos10(a) * 6) >> 12, sy = (gfx_sin10(a) * 6) >> 12;
            gfx_draw_line(fb, wx[w] - sx, by - 6 - sy, wx[w] + sx, by - 6 + sy, col, false);
        }
        /* Rear speed lines */
        for (int s = 0; s < 3; s++) {
            int lx = cx - 64 - hw_wrap((int)frame * 4 + s * 17, 40);
            gfx_hline(fb, lx - 10, lx, by - 8 - s * 4, dim);
        }
    } else if (main_opt == 2u) {
        /* Side-profile Walking Groover */
        int st = (gfx_sin10((uint16_t)((frame * 26u) & 1023u)) * 13) >> 12;
        int lf = (gfx_cos10((uint16_t)((frame * 26u) & 1023u)) * 5) >> 12;
        /* Legs */
        gfx_draw_line(fb, cx, by - 26, cx - (st >> 1), by - 13, dim, false);
        gfx_draw_line(fb, cx - (st >> 1), by - 13, cx - st, by - (lf < 0 ? -lf : 0), dim, false);
        gfx_draw_line(fb, cx, by - 26, cx + (st >> 1), by - 13, col, true);
        gfx_draw_line(fb, cx + (st >> 1), by - 13, cx + st, by - (lf > 0 ? lf : 0), col, true);
        /* Torso & Head */
        gfx_draw_rect(fb, cx - 6, by - 48, 12, 22, col);
        gfx_draw_circle(fb, cx + 1, by - 56, 7, col, true);
        gfx_put_pixel(fb, cx + 5, by - 57, col);
        /* Swinging arms */
        gfx_draw_line(fb, cx, by - 44, cx + st, by - 32, dim, false);
        gfx_draw_line(fb, cx, by - 44, cx - st, by - 30, col, true);
    } else if (main_opt == 3u) {
        /* Cowboy on Galloping Horse */
        int st = (gfx_sin10((uint16_t)((frame * 30u) & 1023u)) * 11) >> 12;
        /* Horse body, neck, head, tail */
        gfx_draw_rect(fb, cx - 26, by - 34, 42, 14, col);
        gfx_draw_line(fb, cx + 14, by - 34, cx + 26, by - 50, col, true);
        gfx_draw_line(fb, cx + 26, by - 50, cx + 36, by - 43, col, true);
        gfx_draw_line(fb, cx + 36, by - 43, cx + 25, by - 38, col, true);
        gfx_draw_line(fb, cx - 26, by - 30, cx - 38, by - 19, dim, false);
        /* 4 galloping legs */
        gfx_draw_line(fb, cx - 20, by - 20, cx - 22 + st, by, col, true);
        gfx_draw_line(fb, cx - 12, by - 20, cx - 12 - st, by, dim, false);
        gfx_draw_line(fb, cx + 8, by - 20, cx + 10 + st, by, col, true);
        gfx_draw_line(fb, cx + 14, by - 20, cx + 14 - st, by, dim, false);
        /* Cowboy torso, head, brimmed hat */
        gfx_draw_rect(fb, cx - 4, by - 50, 10, 16, col);
        gfx_draw_circle(fb, cx + 2, by - 56, 5, col, true);
        gfx_hline(fb, cx - 9, cx + 13, by - 60, col);
        gfx_draw_rect(fb, cx - 3, by - 66, 9, 6, col);
        gfx_draw_line(fb, cx + 6, by - 46, cx + 22, by - 42, dim, false);
    } else {
        /* KZP-style Motorbike + Rider */
        int wx[2] = { cx - 28, cx + 28 };
        for (int w = 0; w < 2; w++) {
            gfx_fill_circle(fb, wx[w], by - 11, 11, body_fill);
            gfx_draw_circle(fb, wx[w], by - 11, 11, col, true);
            gfx_draw_circle(fb, wx[w], by - 11, 7, dim, false);
            uint16_t a = (uint16_t)((dist_px * 22u) & 1023u);
            int sx = (gfx_cos10(a) * 8) >> 12, sy = (gfx_sin10(a) * 8) >> 12;
            gfx_draw_line(fb, wx[w] - sx, by - 11 - sy, wx[w] + sx, by - 11 + sy, col, false);
        }
        /* Frame, fork, fairing */
        gfx_draw_line(fb, cx - 28, by - 11, cx - 10, by - 28, col, true);
        gfx_draw_line(fb, cx - 10, by - 28, cx + 14, by - 28, col, true);
        gfx_draw_line(fb, cx + 28, by - 11, cx + 16, by - 40, col, true);
        gfx_draw_rect(fb, cx + 14, by - 36, 12, 10, col);
        /* Helmeted rider */
        gfx_draw_line(fb, cx - 10, by - 28, cx - 4, by - 46, col, true);
        gfx_draw_circle(fb, cx - 2, by - 52, 6, col, true);
        gfx_hline(fb, cx - 2, cx + 5, by - 52, dim);
        gfx_draw_line(fb, cx - 2, by - 42, cx + 15, by - 38, col, true);
    }
}

static void scene_horizon_render(uint16_t *fb, const viz_frame_t *f, const viz_scene_ctx_t *ctx) {
    uint8_t main_opt = (uint8_t)(((uint16_t)f->params[0] * 5u) >> 8); /* 0=None, 1..4 */
    uint8_t bg_opt   = (uint8_t)(((uint16_t)f->params[1] * 5u) >> 8);
    uint8_t land_opt = (uint8_t)(((uint16_t)f->params[2] * 5u) >> 8);
    uint8_t sky_opt  = (uint8_t)(((uint16_t)f->params[3] * 5u) >> 8);
    uint8_t viz_opt  = (uint8_t)(f->params[4] >> 6);                  /* 0=None, 1..3 */
    uint8_t speed    = (uint8_t)(64u + ((uint16_t)f->params[5] * 3u >> 1)); /* 64..446 (Q8) */
    uint8_t opacity  = f->params[6];
    uint8_t backdrop = f->params[7];

    if (f->flags & VIZ_FLAG_LFO_DRIFT) {
        speed = (uint8_t)(speed + ((ctx->lfo_phase * 24u) >> 8));
    }
    g_hw_dist += speed;
    uint32_t dist_px = g_hw_dist >> 7;

    /* Frequency-split layer energy from the 16 FFT bands */
    uint8_t e_sky  = hw_band_avg(f, ctx, 0, 2);
    uint8_t e_land = hw_band_avg(f, ctx, 3, 5);
    uint8_t e_bg   = hw_band_avg(f, ctx, 6, 9);
    uint8_t e_main = hw_band_avg(f, ctx, 10, 15);
    if (f->flags & VIZ_FLAG_BEAT_PUNCH) {
        uint16_t boost = f->beat_pulse >> 2;
        e_main = (e_main + boost > 255u) ? 255u : (uint8_t)(e_main + boost);
    }

    /* Pull distinct stops from Vizard's active palette so ALGORITHM re-themes cohesively */
    uint16_t sky_col  = viz_palette_sample(f->palette_id, 148);
    uint16_t viz_col  = viz_palette_sample(f->palette_id, 232);
    uint16_t land_col = viz_palette_sample(f->palette_id, 184);
    uint16_t bg_col   = viz_palette_sample(f->palette_id, 212);
    uint16_t main_col = viz_palette_sample(f->palette_id, 250);

    hw_draw_backdrop(fb, backdrop);
    hw_draw_sky(fb, sky_opt, dist_px, ctx->frame_num, e_sky, sky_col, rgb565_scale(sky_col, 115));
    hw_draw_visualizer(fb, viz_opt, f, ctx, viz_col, rgb565_scale(viz_col, 130));
    hw_draw_landscape(fb, land_opt, dist_px, ctx->frame_num, e_land, opacity, land_col, rgb565_scale(land_col, 120));
    if (main_opt || bg_opt || land_opt) {
        hw_draw_road(fb, dist_px, land_col, rgb565_scale(land_col, 110), main_col);
    }
    hw_draw_background(fb, bg_opt, dist_px, ctx->frame_num, e_bg, bg_col, rgb565_scale(bg_col, 125));
    hw_draw_main_char(fb, main_opt, dist_px, ctx->frame_num, e_main, main_col, rgb565_scale(main_col, 135));

    /* Subtle CRT scanlines when FX flag is enabled */
    if (f->flags & VIZ_FLAG_FX_TRAILS) {
        for (int y = 1; y < VIZ_DISP_HEIGHT; y += 3) {
            uint16_t *row = fb + y * VIZ_DISP_WIDTH;
            for (int x = 0; x < VIZ_DISP_WIDTH; x++) {
                row[x] = rgb565_scale(row[x], 200u);
            }
        }
    }
}

/* ============================================================================
 * Scene 6: BBS Custom Shader Preview Upscaler (60x60 or 80x80 indexed -> 240x240)
 * ============================================================================ */
static void scene_preview_init(void) {}

static void scene_preview_render(uint16_t *fb, const viz_frame_t *f, const viz_scene_ctx_t *ctx) {
    if (!ctx->preview || !ctx->preview->active ||
        ctx->preview->width == 0 || ctx->preview->height == 0) {
        gfx_clear(fb, viz_palette_sample(f->palette_id, 0));
        uint16_t c = viz_palette_sample(f->palette_id, 200);
        gfx_draw_rect(fb, 20, 88, 200, 64, c);
        gfx_draw_text(fb, 34, 102, "BBS SHADER PREVIEW", c, 1);
        gfx_draw_text(fb, 42, 122, "AWAITING STREAM...", rgb565_scale(c, 160), 1);
        return;
    }

    const viz_preview_buf_t *pv = ctx->preview;
    uint32_t pw = pv->width;
    uint32_t ph = pv->height;
    for (uint32_t y = 0; y < VIZ_DISP_HEIGHT; y++) {
        uint32_t sy = (y * ph) / VIZ_DISP_HEIGHT;
        const uint8_t *src_row = pv->pixels + sy * pw;
        uint16_t *dst_row = fb + y * VIZ_DISP_WIDTH;
        for (uint32_t x = 0; x < VIZ_DISP_WIDTH; x++) {
            uint32_t sx = (x * pw) / VIZ_DISP_WIDTH;
            uint8_t idx = src_row[sx];
            dst_row[x] = pv->palette_rgb565[idx % pv->palette_size];
        }
    }
}

static const viz_scene_t k_scenes[] = {
    {
        .name = "EYESY ORBIT",
        .param_labels = { "SHAPES", "RADIUS", "SPIN", "TRAILS", "ZOOM", "SIZE", "COLOR", "MORPH" },
        .init = scene_eyesy_init,
        .render = scene_eyesy_render
    },
    {
        .name = "TEK P31 SCOPE",
        .param_labels = { "FREQ X", "FREQ Y", "PHASE", "PERSIST", "DRIFT", "FM MOD", "BLOOM", "GRID" },
        .init = scene_scope_init,
        .render = scene_scope_render
    },
    {
        .name = "ATARI C240",
        .param_labels = { "WIDTH", "HEIGHT", "RINGS", "TRAILS", "CYCLE", "SHAPE", "BOLD", "PULSE" },
        .init = scene_atari_init,
        .render = scene_atari_render
    },
    {
        .name = "LZX RASTER",
        .param_labels = { "WARP", "LINES", "POSTER", "KEY", "FEEDBK", "SCROLL", "FREQ", "SYNC" },
        .init = scene_lzx_init,
        .render = scene_lzx_render
    },
    {
        .name = "DX7 WIREFRAME",
        .param_labels = { "RATIO", "INDEX", "TILT", "TRAILS", "SPEED", "ATTACK", "DECAY", "REL" },
        .init = scene_dx7_init,
        .render = scene_dx7_render
    },
    {
        .name = "HORIZON WORLD",
        .param_labels = { "MAIN", "BG", "LAND", "SKY", "VIZ", "SPEED", "OPAC", "BACK" },
        .init = scene_horizon_init,
        .render = scene_horizon_render
    },
    {
        .name = "BBS SHADER",
        .param_labels = { "K1", "K2", "K3", "K4", "K5", "K6", "K7", "K8" },
        .init = scene_preview_init,
        .render = scene_preview_render
    }
};

uint8_t viz_scenes_count(void) {
    return (uint8_t)(sizeof(k_scenes) / sizeof(k_scenes[0]));
}

const viz_scene_t *viz_scene_get(uint8_t scene_id) {
    uint8_t n = viz_scenes_count();
    return &k_scenes[scene_id % n];
}

void viz_scenes_init_all(void) {
    uint8_t n = viz_scenes_count();
    for (uint8_t i = 0; i < n; i++) {
        if (k_scenes[i].init) k_scenes[i].init();
    }
}
