#ifndef FM1_VIZ_SPLASH_H
#define FM1_VIZ_SPLASH_H

#include <stdint.h>
#include <stdbool.h>

#define VIZ_SPLASH_DURATION_MS 2000u

/* Render the 240x240 VizardFM boot splash for elapsed_ms in [0..VIZ_SPLASH_DURATION_MS].
 * Returns true while splash is still running, false once elapsed_ms >= VIZ_SPLASH_DURATION_MS. */
bool viz_splash_render(uint16_t *fb, uint32_t elapsed_ms);

#endif /* FM1_VIZ_SPLASH_H */
