#ifndef FM1_VIZ_SCENE_COMMON_H
#define FM1_VIZ_SCENE_COMMON_H

#include "../scene.h"
#include "../gfx.h"
#include "../palettes.h"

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

extern const viz_scene_t g_scene_logo;
extern const viz_scene_t g_scene_eyesy;
extern const viz_scene_t g_scene_scope;
extern const viz_scene_t g_scene_atari;
extern const viz_scene_t g_scene_lzx;
extern const viz_scene_t g_scene_dx7;
extern const viz_scene_t g_scene_horizon;
extern const viz_scene_t g_scene_zenith;
extern const viz_scene_t g_scene_talking_head;
extern const viz_scene_t g_scene_preview;

#endif /* FM1_VIZ_SCENE_COMMON_H */
