#include "scene_common.h"

/* Scene 3: LZX Videomancer / Rasterizer */
static void scene_lzx_init(void) {}

static void scene_lzx_render(uint16_t *fb, const viz_frame_t *f, const viz_scene_ctx_t *ctx) {
    uint8_t disp_amt = (uint8_t)(8u + (f->params[0] >> 2));
    uint8_t v_freq   = (uint8_t)(2u + (f->params[1] >> 4));
    uint8_t poster   = (uint8_t)(1u + (f->params[2] >> 5));
    uint8_t key_thr  = f->params[3];
    uint8_t fb_mix   = (f->flags & VIZ_FLAG_FX_TRAILS) ? (uint8_t)(140u + (f->params[4] >> 2)) : 0u;
    uint16_t scroll  = (uint16_t)(ctx->frame_num * (1u + (f->params[5] >> 5)));
    uint8_t energy   = effective_energy(f, ctx);

    for (int y = 0; y < VIZ_DISP_HEIGHT; y++) {
        uint8_t band = apply_gain(f->bands[(y * 16) / VIZ_DISP_HEIGHT], ctx->master_gain);
        uint16_t wave_a = (uint16_t)((y * v_freq + scroll) & 1023u);
        int shift = (gfx_sin10(wave_a) * (int)(disp_amt + (band >> 2))) >> 12;

        if ((f->flags & VIZ_FLAG_BEAT_PUNCH) && f->beat_pulse > 140u && ((y >> 3) & 1)) {
            shift += (int)(f->beat_pulse >> 3);
        }

        uint16_t *row = fb + y * VIZ_DISP_WIDTH;
        for (int x = 0; x < VIZ_DISP_WIDTH; x++) {
            int sx = x + shift;
            int saw = (sx * (2 + (f->params[6] >> 6)) + y + (int)scroll) & 255;
            int tri = (saw < 128) ? (saw << 1) : ((255 - saw) << 1);
            int luma = (tri + band + (energy >> 2)) >> 1;
            if (luma > 255) luma = 255;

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

const viz_scene_t g_scene_lzx = {
    .name = "LZX RASTER",
    .param_labels = { "WARP", "LINES", "POSTER", "KEY", "FEEDBK", "SCROLL", "FREQ", "SYNC" },
    .init = scene_lzx_init,
    .render = scene_lzx_render
};
