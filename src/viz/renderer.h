#ifndef FM1_VIZ_RENDERER_H
#define FM1_VIZ_RENDERER_H

#include <stdint.h>
#include <stdbool.h>
#include "../core/viz_frame.h"
#include "scene.h"

typedef struct {
    uint16_t         framebuffer[VIZ_DISP_PIXELS]; /* 240x240 RGB565 (115,200 bytes) */
    uint32_t         frame_count;
    uint8_t          lfo_phase;
    uint16_t         spin_angle;                   /* Q10 continuous rotation angle for Spin stinger */
    uint32_t         rng_state;
    viz_preview_buf_t preview;
} viz_renderer_t;

void      viz_renderer_init(viz_renderer_t *r);
void      viz_renderer_render_frame(viz_renderer_t *r,
                                    const viz_frame_t *frame,
                                    uint16_t stinger_mask,
                                    uint8_t master_gain,
                                    uint32_t now_ms);
uint16_t *viz_renderer_fb(viz_renderer_t *r);
uint16_t *viz_renderer_display_fb(viz_renderer_t *r);

#endif /* FM1_VIZ_RENDERER_H */
