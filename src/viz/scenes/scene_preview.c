#include "scene_common.h"

/* Scene 6: BBS Custom Shader Preview Upscaler (60x60 or 80x80 indexed -> 240x240) */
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

const viz_scene_t g_scene_preview = {
    .name = "BBS SHADER",
    .param_labels = { "K1", "K2", "K3", "K4", "K5", "K6", "K7", "K8" },
    .init = scene_preview_init,
    .render = scene_preview_render
};
