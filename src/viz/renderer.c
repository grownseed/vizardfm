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

void viz_renderer_set_worker(viz_renderer_t *r, viz_worker_run_t run, viz_worker_wait_t wait) {
    if (!r) return;
    r->worker_run  = run;
    r->worker_wait = wait;
}

/* Tear-free full-resolution inverse-mapped 2D rotation & UI-isolated display scratch (115.2 KiB). */
static uint16_t s_spin_src[VIZ_DISP_PIXELS];

/* ---- Dual-core row-band job dispatcher (CPU0: rows [0, 120), CPU1: rows [120, 240)) ---- */
typedef struct {
    uint16_t *dst;
    const uint16_t *src;
    int32_t   a;
    int32_t   b;
    int32_t   c;
    int32_t   d;
    uint32_t  u;
    void    (*band_fn)(const void *job, int y0, int y1);
} viz_band_job_t;

static viz_band_job_t s_band_job;

static void viz_band_worker_entry(uint32_t arg) {
    (void)arg;
    s_band_job.band_fn(&s_band_job, VIZ_DISP_HEIGHT / 2, VIZ_DISP_HEIGHT);
}

static void viz_dispatch_bands(viz_renderer_t *r, const viz_band_job_t *job) {
    s_band_job = *job;
    if (r && r->worker_run && r->worker_wait && r->worker_run(viz_band_worker_entry, 0u)) {
        job->band_fn(&s_band_job, 0, VIZ_DISP_HEIGHT / 2);
        if (r->worker_wait() == 0) {
            r->dual_core_jobs++;
            return;
        }
        /* Worker retired or timed out: finish bottom half seamlessly on CPU0 */
        job->band_fn(&s_band_job, VIZ_DISP_HEIGHT / 2, VIZ_DISP_HEIGHT);
        return;
    }
    job->band_fn(&s_band_job, 0, VIZ_DISP_HEIGHT);
}

static void band_copy_rows(const void *vp, int y0, int y1) {
    const viz_band_job_t *j = (const viz_band_job_t *)vp;
    size_t off = (size_t)y0 * VIZ_DISP_WIDTH;
    size_t bytes = (size_t)(y1 - y0) * VIZ_DISP_WIDTH * sizeof(uint16_t);
    memcpy(j->dst + off, j->src + off, bytes);
}

static void band_sym_2way(const void *vp, int y0, int y1) {
    const viz_band_job_t *j = (const viz_band_job_t *)vp;
    const int half_w = VIZ_DISP_WIDTH / 2;
    for (int y = y0; y < y1; y++) {
        uint16_t *row = j->dst + y * VIZ_DISP_WIDTH;
        for (int x = 0; x < half_w; x++) {
            row[VIZ_DISP_WIDTH - 1 - x] = row[x];
        }
    }
}

static void apply_symmetry(viz_renderer_t *r, uint16_t *fb, viz_symmetry_t sym) {
    if (sym == VIZ_SYM_OFF) return;

    const int half_h = VIZ_DISP_HEIGHT / 2;

    /* 2-way: mirror left half onto right half (parallel across CPU0 + CPU1) */
    viz_band_job_t job = { .dst = fb, .band_fn = band_sym_2way };
    viz_dispatch_bands(r, &job);

    /* 4-way: also mirror top half onto bottom half */
    if (sym == VIZ_SYM_4WAY) {
        for (int y = 0; y < half_h; y++) {
            const uint16_t *src = fb + y * VIZ_DISP_WIDTH;
            uint16_t *dst = fb + (VIZ_DISP_HEIGHT - 1 - y) * VIZ_DISP_WIDTH;
            memcpy(dst, src, VIZ_DISP_WIDTH * sizeof(uint16_t));
        }
    }
}

static void band_spin_rows(const void *vp, int y0, int y1) {
    const viz_band_job_t *j = (const viz_band_job_t *)vp;
    const int32_t cy     = VIZ_DISP_HEIGHT / 2;
    const int32_t cs     = j->a;
    const int32_t sn     = j->b;
    const int32_t base_u = j->c;
    const int32_t base_v = j->d;
    for (int y = y0; y < y1; y++) {
        int32_t dy = y - cy;
        int32_t u = base_u + dy * sn;
        int32_t v = base_v + dy * cs;
        uint16_t *dst = j->dst + y * VIZ_DISP_WIDTH;
        for (int x = 0; x < VIZ_DISP_WIDTH; x++) {
            int sx = u >> 12;
            int sy = v >> 12;
            dst[x] = ((unsigned)sx < VIZ_DISP_WIDTH && (unsigned)sy < VIZ_DISP_HEIGHT)
                         ? j->src[sy * VIZ_DISP_WIDTH + sx]
                         : 0u;
            u += cs;
            v -= sn;
        }
    }
}

static void apply_spin_rotation(viz_renderer_t *r, uint16_t *fb, uint16_t a10) {
    uint16_t ang = a10 & 1023u;
    if (ang == 0u) return;
    viz_band_job_t cpy = { .dst = s_spin_src, .src = fb, .band_fn = band_copy_rows };
    viz_dispatch_bands(r, &cpy);

    const int32_t cx = VIZ_DISP_WIDTH / 2;
    const int32_t cy = VIZ_DISP_HEIGHT / 2;
    int32_t cs = gfx_cos10(ang);
    int32_t sn = gfx_sin10(ang);
    viz_band_job_t rot = {
        .dst     = fb,
        .src     = s_spin_src,
        .a       = cs,
        .b       = sn,
        .c       = (cx << 12) - cx * cs,
        .d       = (cy << 12) + cx * sn,
        .band_fn = band_spin_rows
    };
    viz_dispatch_bands(r, &rot);
}

static void band_pixelate_rows(const void *vp, int y0, int y1) {
    const viz_band_job_t *j = (const viz_band_job_t *)vp;
    for (int y = y0; y < y1; y += 4) {
        for (int x = 0; x < VIZ_DISP_WIDTH; x += 4) {
            uint16_t c = j->dst[y * VIZ_DISP_WIDTH + x];
            gfx_fill_rect(j->dst, x, y, 4, 4, c);
        }
    }
}

static void band_mirror_x_rows(const void *vp, int y0, int y1) {
    const viz_band_job_t *j = (const viz_band_job_t *)vp;
    for (int y = y0; y < y1; y++) {
        uint16_t *row = j->dst + y * VIZ_DISP_WIDTH;
        for (int x = 0; x < VIZ_DISP_WIDTH / 2; x++) {
            uint16_t t = row[x];
            row[x] = row[VIZ_DISP_WIDTH - 1 - x];
            row[VIZ_DISP_WIDTH - 1 - x] = t;
        }
    }
}

static void band_rgb_split_rows(const void *vp, int y0, int y1) {
    const viz_band_job_t *j = (const viz_band_job_t *)vp;
    for (int y = y0; y < y1; y++) {
        uint16_t *row = j->dst + y * VIZ_DISP_WIDTH;
        for (int x = VIZ_DISP_WIDTH - 1; x >= 4; x--) {
            uint16_t r_ch = row[x - 4] & 0xF800u;
            uint16_t gb   = row[x]     & 0x07FFu;
            row[x] = (uint16_t)(r_ch | gb);
        }
    }
}

static void band_solarize_rows(const void *vp, int y0, int y1) {
    const viz_band_job_t *j = (const viz_band_job_t *)vp;
    int i0 = y0 * VIZ_DISP_WIDTH, i1 = y1 * VIZ_DISP_WIDTH;
    for (int i = i0; i < i1; i++) {
        uint16_t c = j->dst[i];
        if ((c & 0x07E0u) > 0x03E0u) j->dst[i] = (uint16_t)(~c);
    }
}

static void band_invert_rows(const void *vp, int y0, int y1) {
    const viz_band_job_t *j = (const viz_band_job_t *)vp;
    int i0 = y0 * VIZ_DISP_WIDTH, i1 = y1 * VIZ_DISP_WIDTH;
    for (int i = i0; i < i1; i++) {
        j->dst[i] = (uint16_t)(~j->dst[i]);
    }
}

static void band_phosphor_rows(const void *vp, int y0, int y1) {
    const viz_band_job_t *j = (const viz_band_job_t *)vp;
    uint16_t flash = (uint16_t)j->u;
    int i0 = y0 * VIZ_DISP_WIDTH, i1 = y1 * VIZ_DISP_WIDTH;
    for (int i = i0; i < i1; i++) {
        j->dst[i] = rgb565_lerp(j->dst[i], flash, 160);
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
        viz_band_job_t job = { .dst = fb, .band_fn = band_pixelate_rows };
        viz_dispatch_bands(r, &job);
    }

    if (stingers & VIZ_STINGER_CAMERA_SPIN) {
        /* Continuous smooth 360-degree camera spin while held (~1.3 rev/s at 60fps) */
        r->spin_angle = (uint16_t)((r->spin_angle + 22u) & 1023u);
        apply_spin_rotation(r, fb, r->spin_angle);
    }

    if (stingers & VIZ_STINGER_MIRROR_X) {
        viz_band_job_t job = { .dst = fb, .band_fn = band_mirror_x_rows };
        viz_dispatch_bands(r, &job);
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
        viz_band_job_t job = { .dst = fb, .band_fn = band_rgb_split_rows };
        viz_dispatch_bands(r, &job);
    }

    if (stingers & VIZ_STINGER_SOLARIZE) {
        viz_band_job_t job = { .dst = fb, .band_fn = band_solarize_rows };
        viz_dispatch_bands(r, &job);
    }

    if (stingers & VIZ_STINGER_INVERT) {
        viz_band_job_t job = { .dst = fb, .band_fn = band_invert_rows };
        viz_dispatch_bands(r, &job);
    }

    if (stingers & VIZ_STINGER_PHOSPHOR_FLASH) {
        uint16_t flash = viz_palette_sample(palette_id, 255);
        viz_band_job_t job = { .dst = fb, .u = flash, .band_fn = band_phosphor_rows };
        viz_dispatch_bands(r, &job);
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

    apply_symmetry(r, r->framebuffer, viz_frame_get_symmetry(&eff));
    apply_stingers(r, stinger_mask, eff.palette_id);
}

void viz_renderer_copy_to_display(viz_renderer_t *r) {
    if (!r) return;
    viz_band_job_t cpy = { .dst = s_spin_src, .src = r->framebuffer, .band_fn = band_copy_rows };
    viz_dispatch_bands(r, &cpy);
}

uint16_t *viz_renderer_fb(viz_renderer_t *r) {
    return r->framebuffer;
}

uint16_t *viz_renderer_display_fb(viz_renderer_t *r) {
    (void)r;
    return s_spin_src;
}
