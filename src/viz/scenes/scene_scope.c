#include "scene_common.h"

/* Scene 1: Tektronix P31 / Amber Phosphor X-Y Oscilloscope */
static void scene_scope_init(void) {}

static void scene_scope_render(uint16_t *fb, const viz_frame_t *f, const viz_scene_ctx_t *ctx) {
    uint8_t persist = (f->flags & VIZ_FLAG_FX_TRAILS) ? (uint8_t)(195u + (f->params[3] >> 3)) : 140u;
    gfx_fade(fb, persist);

    uint16_t grat = rgb565_scale(viz_palette_sample(f->palette_id, 108), 116);
    for (int i = 24; i < 240; i += 24) {
        for (int p = 0; p < 240; p += 6) {
            gfx_put_pixel(fb, i, p, grat);
            gfx_put_pixel(fb, p, i, grat);
        }
    }
    for (int t = 0; t < 240; t += 8) {
        gfx_hline(fb, 118, 122, t, grat);
        gfx_vline(fb, t, 118, 122, grat);
    }

    int freq_x = 1 + (f->params[0] >> 5);
    int freq_y = 1 + (f->params[1] >> 5);
    uint16_t phase_off = (uint16_t)((f->params[2] << 2) + (ctx->frame_num * (2u + (f->params[4] >> 5))));
    if (f->flags & VIZ_FLAG_LFO_DRIFT) {
        phase_off = (uint16_t)(phase_off + (ctx->lfo_phase << 2));
    }

    uint8_t energy = effective_energy(f, ctx);
    int amp = 36 + ((energy * 76) >> 8);
    if (amp > 108) amp = 108;

    uint8_t mod_amt = f->params[5];
    uint16_t beam_core = viz_palette_sample(f->palette_id, 192);
    uint16_t beam_glow = rgb565_scale(viz_palette_sample(f->palette_id, 136), 156);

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
            gfx_draw_line(fb, prev_x, prev_y, x, y, beam_core, false);
            gfx_put_pixel_add(fb, x + 1, y, beam_glow);
            gfx_put_pixel_add(fb, x - 1, y, beam_glow);
            gfx_put_pixel_add(fb, x, y + 1, beam_glow);
            gfx_put_pixel_add(fb, x, y - 1, beam_glow);
        }
        prev_x = x;
        prev_y = y;
    }
}

const viz_scene_t g_scene_scope = {
    .name = "TEK P31 SCOPE",
    .param_labels = { "FREQ X", "FREQ Y", "PHASE", "PERSIST", "DRIFT", "FM MOD", "BLOOM", "GRID" },
    .init = scene_scope_init,
    .render = scene_scope_render
};
