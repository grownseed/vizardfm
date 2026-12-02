#include "scene_common.h"

/* Scene 4: 80s DX7 Telemetry Wireframe */
static void scene_dx7_init(void) {}

static void scene_dx7_render(uint16_t *fb, const viz_frame_t *f, const viz_scene_ctx_t *ctx) {
    if (f->flags & VIZ_FLAG_FX_TRAILS) {
        gfx_fade(fb, (uint8_t)(168u + (f->params[3] >> 3)));
    } else {
        gfx_clear(fb, rgb565_scale(viz_palette_sample(f->palette_id, 52), 92));
    }

    uint16_t grid_col = rgb565_scale(viz_palette_sample(f->palette_id, 112), 144);
    gfx_hline(fb, 12, 228, 178, grid_col);
    for (int gx = -4; gx <= 4; gx++) {
        gfx_draw_line(fb, 120 + gx * 12, 178, 120 + gx * 36, 236, grid_col, false);
    }

    int mod_ratio  = 1 + (f->params[0] >> 5);
    int mod_index  = 16 + f->params[1];
    int tilt_y     = 40 + (f->params[2] >> 2);
    int spread_y   = 8 + (f->params[5] >> 5);
    int depth_gain = 192 + (f->params[6] >> 1);
    bool glow_add  = (f->params[7] > 180u);
    uint16_t phase = (uint16_t)((ctx->frame_num * (3u + (f->params[4] >> 5))) & 1023u);
    uint8_t energy = effective_energy(f, ctx);

    const int slices = 7;
    const int pts = 40;
    for (int z = slices - 1; z >= 0; z--) {
        uint8_t band = apply_gain(f->bands[(z * 2) & 15], ctx->master_gain);
        int depth_scale = 256 - z * 24;
        int base_y = 158 - z * spread_y;
        uint16_t col = viz_palette_sample(f->palette_id, (uint8_t)(218 - z * 20));

        int prev_x = 0, prev_y = 0;
        for (int i = 0; i < pts; i++) {
            uint16_t carrier_a = (uint16_t)((i * 26 + phase + z * 40) & 1023u);
            uint16_t mod_a     = (uint16_t)((carrier_a * mod_ratio) & 1023u);
            int16_t  mod_sig   = gfx_sin10(mod_a);
            uint16_t fm_a      = (uint16_t)((carrier_a + ((mod_sig * mod_index) >> 12)) & 1023u);
            int16_t  fm_val    = gfx_sin10(fm_a);

            int wx = ((i - pts / 2) * 5 * depth_scale) >> 8;
            int amp = ((12 + ((band * 28 + energy * 8) >> 8)) * depth_gain) >> 8;
            int wy = ((fm_val * amp) >> 12) * depth_scale >> 8;

            int sx = 120 + wx;
            int sy = base_y - wy + ((z * tilt_y) >> 6);
            if (i > 0) {
                gfx_draw_line(fb, prev_x, prev_y, sx, sy, col, glow_add);
            }
            prev_x = sx;
            prev_y = sy;
        }
    }
}

const viz_scene_t g_scene_dx7 = {
    .name = "DX7 WIREFRAME",
    .param_labels = { "RATIO", "INDEX", "TILT", "TRAILS", "SPEED", "SPREAD", "DEPTH", "GLOW" },
    .init = scene_dx7_init,
    .render = scene_dx7_render
};
