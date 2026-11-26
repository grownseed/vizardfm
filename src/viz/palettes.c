#include "palettes.h"
#include <string.h>

static viz_palette_t g_palettes[VIZ_MAX_PALETTES];
static uint8_t       g_palette_count = VIZ_BUILTIN_PALETTES;

static void fill_ramp(viz_palette_t *p, const char *name,
                      const uint8_t stops[][3], uint8_t n_stops) {
    strncpy(p->name, name, sizeof(p->name) - 1u);
    p->name[sizeof(p->name) - 1u] = '\0';
    for (uint8_t i = 0; i < VIZ_PALETTE_SIZE; i++) {
        uint32_t pos = (uint32_t)i * (uint32_t)(n_stops - 1u) * 256u / (VIZ_PALETTE_SIZE - 1u);
        uint32_t seg = pos >> 8;
        uint32_t frac = pos & 0xFFu;
        if (seg >= (uint32_t)(n_stops - 1u)) {
            seg = (uint32_t)(n_stops - 2u);
            frac = 256u;
        }
        uint8_t r = (uint8_t)((stops[seg][0] * (256u - frac) + stops[seg + 1][0] * frac) >> 8);
        uint8_t g = (uint8_t)((stops[seg][1] * (256u - frac) + stops[seg + 1][1] * frac) >> 8);
        uint8_t b = (uint8_t)((stops[seg][2] * (256u - frac) + stops[seg + 1][2] * frac) >> 8);
        p->colors[i] = rgb565(r, g, b);
    }
}

void viz_palettes_init(void) {
    memset(g_palettes, 0, sizeof(g_palettes));

    /* 0: DX7 Teal / Olive (classic Yamaha DX7 panel inspired) */
    static const uint8_t dx7[][3] = {
        { 10,  14,  12},
        { 22,  52,  46},
        { 36, 128, 114},
        {134, 166,  92},
        {230, 240, 195}
    };
    fill_ramp(&g_palettes[0], "DX7 Teal/Olive", dx7, 5);

    /* 1: Tektronix P31 Green Phosphor */
    static const uint8_t p31[][3] = {
        {  2,  10,   4},
        {  6,  52,  18},
        { 24, 158,  64},
        { 90, 245, 130},
        {225, 255, 232}
    };
    fill_ramp(&g_palettes[1], "P31 Phosphor", p31, 5);

    /* 2: Amber CRT */
    static const uint8_t amber[][3] = {
        { 12,   6,   0},
        { 68,  26,   2},
        {180,  84,   8},
        {255, 176,  32},
        {255, 240, 180}
    };
    fill_ramp(&g_palettes[2], "Amber CRT", amber, 5);

    /* 3: Cyber Magenta */
    static const uint8_t cyber[][3] = {
        { 10,   4,  22},
        { 72,  12, 118},
        {216,  30, 168},
        { 48, 224, 255},
        {250, 244, 255}
    };
    fill_ramp(&g_palettes[3], "Cyber Magenta", cyber, 5);

    /* 4: Monochrome */
    static const uint8_t mono[][3] = {
        {  0,   0,   0},
        { 56,  56,  56},
        {136, 136, 136},
        {210, 210, 210},
        {255, 255, 255}
    };
    fill_ramp(&g_palettes[4], "Monochrome", mono, 5);

    /* 5: Miami Sunset */
    static const uint8_t miami[][3] = {
        { 18,   6,  34},
        {168,  24, 118},
        {255,  74, 110},
        {255, 190,  64},
        {100, 248, 255}
    };
    fill_ramp(&g_palettes[5], "Miami Sunset", miami, 5);

    /* 6: Acid Rainbow */
    static const uint8_t rainbow[][3] = {
        { 10,   8,  24},
        {255,  36, 120},
        {255, 214,  24},
        { 36, 245, 142},
        { 68, 160, 255}
    };
    fill_ramp(&g_palettes[6], "Acid Rainbow", rainbow, 5);

    /* 7: Electric Citrus */
    static const uint8_t citrus[][3] = {
        {  6,  20,  16},
        { 20, 156,  96},
        {168, 242,  40},
        {255, 214,  28},
        {255,  96,  36}
    };
    fill_ramp(&g_palettes[7], "Electric Citrus", citrus, 5);

    /* 8: Vaporwave */
    static const uint8_t vapor[][3] = {
        { 16,  10,  36},
        {120,  64, 230},
        {255, 105, 210},
        { 92, 236, 255},
        {255, 244, 185}
    };
    fill_ramp(&g_palettes[8], "Vaporwave", vapor, 5);

    /* 9: Solar Flare */
    static const uint8_t solar[][3] = {
        { 16,   4,   8},
        {150,  18,  28},
        {255,  86,  16},
        {255, 212,  48},
        {255, 252, 224}
    };
    fill_ramp(&g_palettes[9], "Solar Flare", solar, 5);

    /* 10: Bioluminescent */
    static const uint8_t bio[][3] = {
        {  4,  10,  24},
        { 18,  74, 178},
        { 18, 214, 220},
        {122, 255, 156},
        {238, 255, 250}
    };
    fill_ramp(&g_palettes[10], "Bioluminescent", bio, 5);

    /* 11: Sakura Pop */
    static const uint8_t sakura[][3] = {
        { 24,   8,  28},
        {204,  48, 128},
        {255, 138, 188},
        {146, 242, 216},
        {255, 246, 250}
    };
    fill_ramp(&g_palettes[11], "Sakura Pop", sakura, 5);

    g_palette_count = VIZ_BUILTIN_PALETTES;
}

uint8_t viz_palettes_count(void) {
    return g_palette_count;
}

const viz_palette_t *viz_palette_get(uint8_t palette_id) {
    if (palette_id >= g_palette_count) {
        palette_id %= g_palette_count;
    }
    return &g_palettes[palette_id];
}

uint16_t viz_palette_sample(uint8_t palette_id, uint8_t index_0_255) {
    const viz_palette_t *p = viz_palette_get(palette_id);
    uint8_t idx0 = (uint8_t)(index_0_255 >> 4);
    uint8_t idx1 = (idx0 < 15u) ? (uint8_t)(idx0 + 1u) : 15u;
    uint8_t frac = (uint8_t)((index_0_255 & 0x0Fu) << 4);
    return rgb565_lerp(p->colors[idx0], p->colors[idx1], frac);
}

bool viz_palette_set_user(uint8_t slot, const char *name, const uint16_t colors[16]) {
    uint8_t target = (uint8_t)(VIZ_BUILTIN_PALETTES + slot);
    if (target >= VIZ_MAX_PALETTES || !colors) {
        return false;
    }
    strncpy(g_palettes[target].name, name ? name : "User Palette", sizeof(g_palettes[target].name) - 1u);
    g_palettes[target].name[sizeof(g_palettes[target].name) - 1u] = '\0';
    memcpy(g_palettes[target].colors, colors, sizeof(uint16_t) * VIZ_PALETTE_SIZE);
    if (target + 1u > g_palette_count) {
        g_palette_count = (uint8_t)(target + 1u);
    }
    return true;
}
