#include "scene_common.h"

/* Scene 0: Critter & Guitari EYESY / ETC style */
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
    uint8_t spin_speed = (uint8_t)(1u + (f->params[2] >> 5));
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
    if (count > 2) {
        uint16_t col = viz_palette_sample(f->palette_id, (uint8_t)(180 + (energy >> 2)));
        int orbit0 = 28 + ((base_radius * (128 + apply_gain(f->bands[0], ctx->master_gain))) >> 8);
        int x0 = cx + ((gfx_cos10(base_angle) * orbit0) >> 12);
        int y0 = cy + ((gfx_sin10(base_angle) * orbit0) >> 12);
        gfx_draw_line(fb, prev_x, prev_y, x0, y0, col, true);
    }
}

const viz_scene_t g_scene_eyesy = {
    .name = "EYESY ORBIT",
    .param_labels = { "SHAPES", "RADIUS", "SPIN", "TRAILS", "ZOOM", "SIZE", "COLOR", "MORPH" },
    .init = scene_eyesy_init,
    .render = scene_eyesy_render
};
