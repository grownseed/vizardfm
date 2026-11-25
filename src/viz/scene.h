#ifndef FM1_VIZ_SCENE_H
#define FM1_VIZ_SCENE_H

#include <stdint.h>
#include <stdbool.h>
#include "../core/viz_frame.h"

/* Scene runtime context passed to every modular viz_scene_t */
typedef struct {
    uint32_t frame_num;
    uint32_t time_ms;
    uint8_t  lfo_phase;
    uint8_t  master_gain; /* 0..255 (128 = 100%, 255 = 200%) */
    const viz_preview_buf_t *preview; /* Optional BBS custom shader preview */
} viz_scene_ctx_t;

/* Modular scene engine interface (specs.md Section 6 & 8) */
typedef struct {
    const char *name;
    const char *param_labels[8]; /* 2 pages x 4 knobs */
    void (*init)(void);
    void (*render)(uint16_t *fb, const viz_frame_t *frame, const viz_scene_ctx_t *ctx);
} viz_scene_t;

uint8_t            viz_scenes_count(void);
const viz_scene_t *viz_scene_get(uint8_t scene_id);
void               viz_scenes_init_all(void);

#endif /* FM1_VIZ_SCENE_H */
