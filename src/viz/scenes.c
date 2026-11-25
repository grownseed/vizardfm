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
 * Scene 5: BBS Custom Shader Preview Upscaler (60x60 or 80x80 indexed -> 240x240)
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
