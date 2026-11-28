#include "renderer.h"
#include "palettes.h"
#include "gfx.h"
#include <string.h>

static uint32_t xorshift32(uint32_t *state) {
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

void viz_renderer_init(viz_renderer_t *r) {
    memset(r, 0, sizeof(*r));
    r->rng_state = 0x5A17F109u;
    viz_palettes_init();
    viz_scenes_init_all();
}

static void apply_symmetry(uint16_t *fb, viz_symmetry_t sym) {
    if (sym == VIZ_SYM_OFF) return;

    const int half_w = VIZ_DISP_WIDTH / 2;
    const int half_h = VIZ_DISP_HEIGHT / 2;

    /* 2-way: mirror left half onto right half */
    for (int y = 0; y < VIZ_DISP_HEIGHT; y++) {
        uint16_t *row = fb + y * VIZ_DISP_WIDTH;
        for (int x = 0; x < half_w; x++) {
            row[VIZ_DISP_WIDTH - 1 - x] = row[x];
        }
    }

    /* 4-way: also mirror top half onto bottom half */
    if (sym == VIZ_SYM_4WAY) {
        for (int y = 0; y < half_h; y++) {
            const uint16_t *src = fb + y * VIZ_DISP_WIDTH;
            uint16_t *dst = fb + (VIZ_DISP_HEIGHT - 1 - y) * VIZ_DISP_WIDTH;
            memcpy(dst, src, VIZ_DISP_WIDTH * sizeof(uint16_t));
        }
    }
}

/* Tear-free full-resolution inverse-mapped 2D rotation for the Spin stinger.
 * Uses a static scratch copy (115.2 KiB, well within AC7911B's 432 KiB SRAM)
 * with pure integer Q12 incremental stepping (zero multiplies per pixel). */
static uint16_t s_spin_src[VIZ_DISP_PIXELS];

static void apply_spin_rotation(uint16_t *fb, uint16_t a10) {
    uint16_t ang = a10 & 1023u;
    if (ang == 0u) return;
    memcpy(s_spin_src, fb, VIZ_DISP_FB_BYTES);

    const int32_t cx = VIZ_DISP_WIDTH / 2;
    const int32_t cy = VIZ_DISP_HEIGHT / 2;
    int32_t cs = gfx_cos10(ang);
    int32_t sn = gfx_sin10(ang);
    int32_t base_u = (cx << 12) - cx * cs;
    int32_t base_v = (cy << 12) + cx * sn;

    for (int y = 0; y < VIZ_DISP_HEIGHT; y++) {
        int32_t dy = y - cy;
        int32_t u = base_u + dy * sn;
        int32_t v = base_v + dy * cs;
        uint16_t *dst = fb + y * VIZ_DISP_WIDTH;
        for (int x = 0; x < VIZ_DISP_WIDTH; x++) {
            int sx = u >> 12;
            int sy = v >> 12;
            dst[x] = ((unsigned)sx < VIZ_DISP_WIDTH && (unsigned)sy < VIZ_DISP_HEIGHT)
                         ? s_spin_src[sy * VIZ_DISP_WIDTH + sx]
                         : 0u;
            u += cs;
            v -= sn;
        }
    }
}

static void apply_stingers(viz_renderer_t *r, uint16_t stingers, uint8_t palette_id) {
    if (!(stingers & VIZ_STINGER_CAMERA_SPIN)) {
        r->spin_angle = 0u;
    }
    if (stingers == 0) return;
    uint16_t *fb = r->framebuffer;

    if (stingers & VIZ_STINGER_ZOOM_BURST) {
        gfx_zoom_feedback(fb, NULL, 220u, 245u);
    }

    if (stingers & VIZ_STINGER_SCANLINE_GLITCH) {
        for (int y = 0; y < VIZ_DISP_HEIGHT; y += 2) {
            int shift = (int)(xorshift32(&r->rng_state) % 25u) - 12;
            uint16_t *row = fb + y * VIZ_DISP_WIDTH;
            if (shift > 0) {
                memmove(row + shift, row, (size_t)(VIZ_DISP_WIDTH - shift) * sizeof(uint16_t));
            } else if (shift < 0) {
                int s = -shift;
                memmove(row, row + s, (size_t)(VIZ_DISP_WIDTH - s) * sizeof(uint16_t));
            }
        }
    }

    if (stingers & VIZ_STINGER_PIXELATE) {
        for (int y = 0; y < VIZ_DISP_HEIGHT; y += 4) {
            for (int x = 0; x < VIZ_DISP_WIDTH; x += 4) {
                uint16_t c = fb[y * VIZ_DISP_WIDTH + x];
                gfx_fill_rect(fb, x, y, 4, 4, c);
            }
        }
    }

    if (stingers & VIZ_STINGER_CAMERA_SPIN) {
        /* Continuous smooth 360-degree camera spin while held (~1.3 rev/s at 60fps) */
        r->spin_angle = (uint16_t)((r->spin_angle + 22u) & 1023u);
        apply_spin_rotation(fb, r->spin_angle);
    }

    if (stingers & VIZ_STINGER_MIRROR_X) {
        for (int y = 0; y < VIZ_DISP_HEIGHT; y++) {
            uint16_t *row = fb + y * VIZ_DISP_WIDTH;
            for (int x = 0; x < VIZ_DISP_WIDTH / 2; x++) {
                uint16_t t = row[x];
                row[x] = row[VIZ_DISP_WIDTH - 1 - x];
                row[VIZ_DISP_WIDTH - 1 - x] = t;
            }
        }
    }

    if (stingers & VIZ_STINGER_MIRROR_Y) {
        for (int y = 0; y < VIZ_DISP_HEIGHT / 2; y++) {
            uint16_t *r0 = fb + y * VIZ_DISP_WIDTH;
            uint16_t *r1 = fb + (VIZ_DISP_HEIGHT - 1 - y) * VIZ_DISP_WIDTH;
            for (int x = 0; x < VIZ_DISP_WIDTH; x++) {
                uint16_t t = r0[x];
                r0[x] = r1[x];
                r1[x] = t;
            }
        }
    }

    if (stingers & VIZ_STINGER_RGB_SPLIT) {
        for (int y = 0; y < VIZ_DISP_HEIGHT; y++) {
            uint16_t *row = fb + y * VIZ_DISP_WIDTH;
            for (int x = VIZ_DISP_WIDTH - 1; x >= 4; x--) {
                uint16_t r_ch = row[x - 4] & 0xF800u;
                uint16_t gb   = row[x]     & 0x07FFu;
                row[x] = (uint16_t)(r_ch | gb);
            }
        }
    }

    if (stingers & VIZ_STINGER_SOLARIZE) {
        for (int i = 0; i < VIZ_DISP_PIXELS; i++) {
            uint16_t c = fb[i];
            if ((c & 0x07E0u) > 0x03E0u) fb[i] = (uint16_t)(~c);
        }
    }

    if (stingers & VIZ_STINGER_INVERT) {
        for (int i = 0; i < VIZ_DISP_PIXELS; i++) {
            fb[i] = (uint16_t)(~fb[i]);
        }
    }

    if (stingers & VIZ_STINGER_PHOSPHOR_FLASH) {
        uint16_t flash = viz_palette_sample(palette_id, 255);
        for (int i = 0; i < VIZ_DISP_PIXELS; i++) {
            fb[i] = rgb565_lerp(fb[i], flash, 160);
        }
    }

    if (stingers & VIZ_STINGER_WHITE_NOISE) {
        for (int i = 0; i < VIZ_DISP_PIXELS; i += 2) {
            uint8_t n = (uint8_t)(xorshift32(&r->rng_state) & 0xFFu);
            fb[i] = rgb565_add(fb[i], rgb565(n, n, n));
        }
    }

    if ((stingers & VIZ_STINGER_STROBE_BLACK) && (r->frame_count & 2u)) {
        gfx_clear(fb, 0);
    }
}

void viz_renderer_render_frame(viz_renderer_t *r,
                               const viz_frame_t *frame,
                               uint16_t stinger_mask,
                               uint8_t master_gain,
                               uint32_t now_ms) {
    if (!r || !frame) return;

    /* Respect PLAY freeze flag */
    if (frame->flags & VIZ_FLAG_FREEZE) {
        return;
    }

    r->frame_count++;
    if (frame->flags & VIZ_FLAG_LFO_DRIFT) {
        r->lfo_phase = (uint8_t)(r->lfo_phase + 2u);
    }

    /* Apply autonomous LFO drift and momentary beat drop / hue rotate stingers onto local copy.
     * Note: Discrete-option scenes (Vizard Hat, Horizon, Zenith, Talking Head) use K1-K4/K5 as
     * discrete selectors, so never oscillate params[0]/params[2] on them. */
    viz_frame_t eff = *frame;
    if ((eff.flags & VIZ_FLAG_LFO_DRIFT) &&
        eff.scene_id != VIZ_SCENE_LOGO &&
        eff.scene_id != VIZ_SCENE_HORIZON &&
        eff.scene_id != VIZ_SCENE_ZENITH &&
        eff.scene_id != VIZ_SCENE_TALKING_HEAD) {
        int8_t lfo1 = gfx_sin8(r->lfo_phase);
        int8_t lfo2 = gfx_cos8((uint8_t)(r->lfo_phase >> 1));
        int p0 = (int)eff.params[0] + (lfo1 >> 2);
        int p2 = (int)eff.params[2] + (lfo2 >> 2);
        eff.params[0] = (uint8_t)(p0 < 0 ? 0 : (p0 > 255 ? 255 : p0));
        eff.params[2] = (uint8_t)(p2 < 0 ? 0 : (p2 > 255 ? 255 : p2));
    }
    if (stinger_mask & VIZ_STINGER_BEAT_DROP) {
        eff.beat_pulse = 255u;
        eff.rms = 255u;
    }
    if (stinger_mask & VIZ_STINGER_HUE_ROTATE) {
        eff.palette_id = (uint8_t)((eff.palette_id + (r->frame_count >> 2)) % viz_palettes_count());
    }
    /* Advance smooth global color palette crossfade (~0.75s, instant during Hue Rotate stinger) */
    viz_palettes_tick(eff.palette_id, (stinger_mask & VIZ_STINGER_HUE_ROTATE) != 0u);
    if (stinger_mask & VIZ_STINGER_TRAIL_MAX) {
        eff.flags |= VIZ_FLAG_FX_TRAILS;
        eff.params[3] = 255u;
    }

    /* Expire stale custom shader preview after 2.5s of no stream */
    if (r->preview.active && (int32_t)(now_ms - r->preview.last_rx_ms) > 2500) {
        r->preview.active = 0u;
    }

    viz_scene_ctx_t ctx = {
        .frame_num   = r->frame_count,
        .time_ms     = now_ms,
        .lfo_phase   = r->lfo_phase,
        .master_gain = master_gain,
        .preview     = &r->preview
    };

    const viz_scene_t *scene = viz_scene_get(eff.scene_id);
    scene->render(r->framebuffer, &eff, &ctx);

    apply_symmetry(r->framebuffer, viz_frame_get_symmetry(&eff));
    apply_stingers(r, stinger_mask, eff.palette_id);
}

uint16_t *viz_renderer_fb(viz_renderer_t *r) {
    return r->framebuffer;
}

uint16_t *viz_renderer_display_fb(viz_renderer_t *r) {
    (void)r;
    return s_spin_src;
}
