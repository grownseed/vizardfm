#ifndef FM1_VIZ_PALETTES_H
#define FM1_VIZ_PALETTES_H

#include <stdint.h>
#include <stdbool.h>
#include "../core/config.h"

#define VIZ_PALETTE_SIZE 16u

typedef struct {
    char     name[20];
    uint16_t colors[VIZ_PALETTE_SIZE]; /* RGB565 gradient / indexed entries */
} viz_palette_t;

/* Pack 8-bit R,G,B into RGB565 */
static inline uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
    return (uint16_t)((((uint16_t)(r & 0xF8u)) << 8) |
                      (((uint16_t)(g & 0xFCu)) << 3) |
                      (((uint16_t)(b & 0xF8u)) >> 3));
}

/* Fast RGB565 scale by 0..255 factor (0 = black, 255 = full) */
static inline uint16_t rgb565_scale(uint16_t c, uint8_t factor) {
    uint32_t r = (c >> 11) & 0x1Fu;
    uint32_t g = (c >> 5)  & 0x3Fu;
    uint32_t b =  c        & 0x1Fu;
    r = (r * factor) >> 8;
    g = (g * factor) >> 8;
    b = (b * factor) >> 8;
    return (uint16_t)((r << 11) | (g << 5) | b);
}

/* Additive saturating blend of two RGB565 colors */
static inline uint16_t rgb565_add(uint16_t a, uint16_t b) {
    uint32_t r = ((a >> 11) & 0x1Fu) + ((b >> 11) & 0x1Fu);
    uint32_t g = ((a >> 5)  & 0x3Fu) + ((b >> 5)  & 0x3Fu);
    uint32_t bl = (a & 0x1Fu) + (b & 0x1Fu);
    if (r > 31u) r = 31u;
    if (g > 63u) g = 63u;
    if (bl > 31u) bl = 31u;
    return (uint16_t)((r << 11) | (g << 5) | bl);
}

/* Linear blend between a and b with alpha 0..255 */
static inline uint16_t rgb565_lerp(uint16_t a, uint16_t b, uint8_t t) {
    uint32_t inv = 255u - t;
    uint32_t r = (((a >> 11) & 0x1Fu) * inv + ((b >> 11) & 0x1Fu) * t) >> 8;
    uint32_t g = (((a >> 5)  & 0x3Fu) * inv + ((b >> 5)  & 0x3Fu) * t) >> 8;
    uint32_t bl = ((a & 0x1Fu) * inv + (b & 0x1Fu) * t) >> 8;
    return (uint16_t)((r << 11) | (g << 5) | bl);
}

/* World theme metadata (palettes 12..27 carry exact multi-layer phosphor themes;
 * palettes 0..11 and custom user palettes derive backdrops & 5 layer stops automatically) */
typedef struct {
    uint16_t bd_top;
    uint16_t bd_mid;
    uint16_t bd_bot;
    uint16_t c_main;
    uint16_t c_bg;
    uint16_t c_mid;   /* Landscape (Horizon) / Troposphere (Zenith) */
    uint16_t c_viz;
    uint16_t c_far;   /* Sky (Horizon) / Ground (Zenith) */
} viz_world_colors_t;

void                 viz_palettes_init(void);
void                 viz_palettes_tick(uint8_t target_palette_id, bool instant);
uint8_t              viz_palettes_count(void);
const viz_palette_t *viz_palette_get(uint8_t palette_id);
uint16_t             viz_palette_sample(uint8_t palette_id, uint8_t index_0_255);
void                 viz_palette_world_colors(uint8_t palette_id, viz_world_colors_t *out);
bool                 viz_palette_set_user(uint8_t slot, const char *name, const uint16_t colors[16]);

#endif /* FM1_VIZ_PALETTES_H */
