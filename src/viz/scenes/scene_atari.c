#include "scene_common.h"

/* Scene 2: Atari Video Music (C240) */
static void scene_atari_init(void) {}

static void scene_atari_render(uint16_t *fb, const viz_frame_t *f, const viz_scene_ctx_t *ctx) {
    if (f->flags & VIZ_FLAG_FX_TRAILS) {
        gfx_fade(fb, (uint8_t)(160u + (f->params[3] >> 2)));
    } else {
        gfx_clear(fb, rgb565_scale(viz_palette_sample(f->palette_id, 52), 88));
    }

    int cx = 120, cy = 120;
    int aspect_x = 64 + (f->params[0] >> 1);
    int aspect_y = 64 + (f->params[1] >> 1);
    int rings = 6 + (f->params[2] >> 5);
    uint8_t pulse_shift = (uint8_t)((ctx->frame_num * (1u + (f->params[4] >> 7))) & 255u);
    uint8_t energy = effective_energy(f, ctx);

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
        uint8_t color_idx = (uint8_t)(64u + ((((uint32_t)(i * 22 + pulse_shift + (band >> 1)) & 0xFFu) * 160u) >> 8));
        uint16_t col = viz_palette_sample(f->palette_id, color_idx);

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

const viz_scene_t g_scene_atari = {
    .name = "ATARI C240",
    .param_labels = { "WIDTH", "HEIGHT", "RINGS", "TRAILS", "CYCLE", "SHAPE", "BOLD", "PULSE" },
    .init = scene_atari_init,
    .render = scene_atari_render
};
