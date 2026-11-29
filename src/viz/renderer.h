#ifndef FM1_VIZ_RENDERER_H
#define FM1_VIZ_RENDERER_H

#include <stdint.h>
#include <stdbool.h>
#include "../core/viz_frame.h"
#include "scene.h"

/* Optional second-core worker hooks (e.g. FM-1 CPU1 via fm1_cpu1_run / fm1_cpu1_wait).
 * run(fn, arg) returns 1 if dispatched to the worker core, 0 to execute inline on CPU0.
 * wait() returns 0 on completion, -1 if the worker failed/retired (caller retries on CPU0). */
typedef void (*viz_worker_fn_t)(uint32_t arg);
typedef int  (*viz_worker_run_t)(viz_worker_fn_t fn, uint32_t arg);
typedef int  (*viz_worker_wait_t)(void);

typedef struct {
    uint16_t          framebuffer[VIZ_DISP_PIXELS]; /* 240x240 RGB565 (115,200 bytes) */
    uint32_t          frame_count;
    uint8_t           lfo_phase;
    uint16_t          spin_angle;                   /* Q10 continuous rotation angle for Spin stinger */
    uint32_t          rng_state;
    viz_preview_buf_t preview;
    viz_worker_run_t  worker_run;
    viz_worker_wait_t worker_wait;
    uint32_t          dual_core_jobs;
} viz_renderer_t;

void      viz_renderer_init(viz_renderer_t *r);
void      viz_renderer_set_worker(viz_renderer_t *r, viz_worker_run_t run, viz_worker_wait_t wait);
void      viz_renderer_render_frame(viz_renderer_t *r,
                                    const viz_frame_t *frame,
                                    uint16_t stinger_mask,
                                    uint8_t master_gain,
                                    uint32_t now_ms);
void      viz_renderer_copy_to_display(viz_renderer_t *r);
uint16_t *viz_renderer_fb(viz_renderer_t *r);
uint16_t *viz_renderer_display_fb(viz_renderer_t *r);

#endif /* FM1_VIZ_RENDERER_H */
