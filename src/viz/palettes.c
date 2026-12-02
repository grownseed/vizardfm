#include "palettes.h"
#include <string.h>

static viz_palette_t      g_palettes[VIZ_MAX_PALETTES];
static uint8_t            g_palette_count = VIZ_BUILTIN_PALETTES;

/* Smooth crossfade state for palette transitions (~0.75s at 60 fps) */
static bool               g_fade_init = false;
static uint8_t            g_fade_target = 0;
static uint8_t            g_fade_t = 255u; /* 0..255 (255 = settled on target) */
static uint16_t           g_fade_from_c[VIZ_PALETTE_SIZE];
static uint16_t           g_fade_cur_c[VIZ_PALETTE_SIZE];
static viz_world_colors_t g_fade_from_w;
static viz_world_colors_t g_fade_cur_w;

static void raw_world_colors(uint8_t palette_id, viz_world_colors_t *out);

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

    /* 12..27: The 16 Horizon/Zenith World phosphor & neon themes (now available to ALL presets!) */
    static const uint8_t k_ph[12][3] = {
        {165, 241, 210}, /* 0: Mint phosphor */
        {129, 201, 207}, /* 1: Ice blue */
        {255, 101, 149}, /* 2: Hot pink */
        {246, 201, 120}, /* 3: Amber terminal */
        {179, 160, 238}, /* 4: Violet haze */
        {224, 229, 221}, /* 5: Paper white */
        {255,  61, 127}, /* 6: Neon coral */
        {  0, 240, 255}, /* 7: Electric cyan */
        {200, 255,  46}, /* 8: Acid lime */
        {255, 138,  43}, /* 9: Tangerine flare */
        {255, 216,  59}, /* 10: Solar yellow */
        {217, 102, 255}  /* 11: Hyper magenta */
    };
    static const struct {
        const char *name;
        uint8_t bd0[3];
        uint8_t bd1[3];
        uint8_t c_main, c_bg, c_mid, c_viz, c_far;
    } k_world[16] = {
        { "Phosphor Classic", {  0,  0,  0}, {  0,  0,  0},  0,  3,  1,  5,  2 },
        { "Midnight Neon",    {  8, 11, 18}, {  8, 11, 18},  2,  4,  1,  0,  3 },
        { "Blue Hour",        { 16, 44, 70}, {  8, 11, 18},  1,  5,  0,  1,  3 },
        { "Afterglow",        { 53, 20, 36}, { 22, 16, 26},  3,  2,  4,  5,  3 },
        { "Arcade Dusk",      { 39, 27, 60}, { 11, 21, 24},  2,  1,  4,  3,  2 },
        { "Aurora",           {  7, 48, 44}, { 16, 30, 43},  0,  1,  0,  5,  4 },
        { "Deep Teal",        {  9, 35, 41}, {  9, 35, 41},  0,  5,  1,  0,  3 },
        { "Paper CRT",        {  0,  0,  0}, {  0,  0,  0},  5,  5,  1,  5,  5 },
        { "Miami Vice",       { 44, 11, 58}, { 18, 26, 48},  6,  7, 11, 10,  9 },
        { "Tropical Neon",    {  7, 46, 58}, { 10, 28, 42},  8,  6,  7, 10,  9 },
        { "Acid Candy",       { 34,  8, 54}, { 16, 20, 42},  8, 11,  7,  6, 10 },
        { "Synthwave Gold",   { 42, 10, 36}, { 20, 12, 30}, 10,  9,  6,  7, 11 },
        { "Prism Pop",        { 20, 16, 56}, { 14, 20, 36},  7, 10,  6,  8, 11 },
        { "Cyber Citrus",     { 10, 36, 28}, {  9, 20, 24},  8, 10,  9,  7,  6 },
        { "Ultraviolet",      { 24,  6, 56}, { 12,  8, 32}, 11,  7,  6,  8, 10 },
        { "Coral Reef",       { 10, 44, 68}, { 28, 24, 48},  9,  6,  7,  8, 10 }
    };
    for (uint8_t i = 0; i < 16u; i++) {
        uint8_t stops[5][3] = {
            { k_world[i].bd0[0], k_world[i].bd0[1], k_world[i].bd0[2] },
            { k_ph[k_world[i].c_far][0],  k_ph[k_world[i].c_far][1],  k_ph[k_world[i].c_far][2]  },
            { k_ph[k_world[i].c_mid][0],  k_ph[k_world[i].c_mid][1],  k_ph[k_world[i].c_mid][2]  },
            { k_ph[k_world[i].c_bg][0],   k_ph[k_world[i].c_bg][1],   k_ph[k_world[i].c_bg][2]   },
            { k_ph[k_world[i].c_main][0], k_ph[k_world[i].c_main][1], k_ph[k_world[i].c_main][2] }
        };
        fill_ramp(&g_palettes[12u + i], k_world[i].name, stops, 5);
    }

    g_palette_count = VIZ_BUILTIN_PALETTES;
    g_fade_init = false;
    g_fade_target = 0;
    g_fade_t = 255u;
}

static uint16_t raw_palette_sample(uint8_t palette_id, uint8_t index_0_255) {
    const viz_palette_t *p = viz_palette_get(palette_id);
    uint8_t idx0 = (uint8_t)(index_0_255 >> 4);
    uint8_t idx1 = (idx0 < 15u) ? (uint8_t)(idx0 + 1u) : 15u;
    uint8_t frac = (uint8_t)((index_0_255 & 0x0Fu) << 4);
    return rgb565_lerp(p->colors[idx0], p->colors[idx1], frac);
}

static void raw_world_colors(uint8_t palette_id, viz_world_colors_t *out) {
    if (!out) return;
    if (palette_id >= g_palette_count) palette_id %= g_palette_count;

    if (palette_id >= 12u && palette_id < 28u) {
        static const uint16_t k_ph565[12] = {
            0xA79Au, 0x8659u, 0xFB32u, 0xF64Fu, 0xB51Du, 0xE73Bu,
            0xF9EFu, 0x079Fu, 0xCFE5u, 0xFC45u, 0xFEC7u, 0xDB3Fu
        };
        /* Full 3-stop BBS backdrop gradients (bd_top -> bd_mid -> bd_bot) with modest
         * ST7789 dark-end lift so every theme's sky & mood pop clearly on the 240x240 TFT. */
        static const struct {
            uint8_t top[3], mid[3], bot[3];
            uint8_t c_main, c_bg, c_mid, c_viz, c_far;
        } k_wt[16] = {
            { {  0,  0,  0}, {  4, 22, 16}, {  0,  0,  0},  0,  3,  1,  5,  2 }, /* Phosphor Classic */
            { { 16, 20, 38}, { 36, 24, 68}, { 10, 14, 26},  2,  4,  1,  0,  3 }, /* Midnight Neon */
            { { 24, 64,104}, { 36, 92,110}, { 12, 20, 36},  1,  5,  0,  1,  3 }, /* Blue Hour */
            { { 78, 30, 56}, {148, 64, 56}, { 34, 24, 42},  3,  2,  4,  5,  3 }, /* Afterglow */
            { { 58, 40, 92}, { 48, 86,114}, { 18, 32, 40},  2,  1,  4,  3,  2 }, /* Arcade Dusk */
            { { 12, 72, 66}, { 32,112,108}, { 24, 44, 64},  0,  1,  0,  5,  4 }, /* Aurora */
            { { 14, 54, 62}, { 24, 82, 92}, { 12, 42, 50},  0,  5,  1,  0,  3 }, /* Deep Teal */
            { {  0,  0,  0}, { 14, 16, 18}, {  0,  0,  0},  5,  5,  1,  5,  5 }, /* Paper CRT */
            { { 66, 16, 88}, {158, 32,116}, { 28, 40, 72},  6,  7, 11, 10,  9 }, /* Miami Vice */
            { { 12, 68, 88}, { 26,124,126}, { 16, 42, 64},  8,  6,  7, 10,  9 }, /* Tropical Neon */
            { { 52, 14, 84}, {114, 28,124}, { 26, 30, 64},  8, 11,  7,  6, 10 }, /* Acid Candy */
            { { 64, 18, 56}, {158, 48, 58}, { 30, 20, 48}, 10,  9,  6,  7, 11 }, /* Synthwave Gold */
            { { 32, 26, 86}, { 56, 68,138}, { 22, 30, 56},  7, 10,  6,  8, 11 }, /* Prism Pop */
            { { 16, 56, 44}, { 38, 98, 60}, { 14, 32, 38},  8, 10,  9,  7,  6 }, /* Cyber Citrus */
            { { 38, 12, 88}, { 96, 28,156}, { 20, 14, 52}, 11,  7,  6,  8, 10 }, /* Ultraviolet */
            { { 18, 66,102}, { 36,122,142}, { 44, 36, 74},  9,  6,  7,  8, 10 }  /* Coral Reef */
        };
        uint8_t idx = (uint8_t)(palette_id - 12u);
        out->bd_top = rgb565(k_wt[idx].top[0], k_wt[idx].top[1], k_wt[idx].top[2]);
        out->bd_mid = rgb565(k_wt[idx].mid[0], k_wt[idx].mid[1], k_wt[idx].mid[2]);
        out->bd_bot = rgb565(k_wt[idx].bot[0], k_wt[idx].bot[1], k_wt[idx].bot[2]);
        out->c_main = k_ph565[k_wt[idx].c_main];
        out->c_bg   = k_ph565[k_wt[idx].c_bg];
        out->c_mid  = k_ph565[k_wt[idx].c_mid];
        out->c_viz  = k_ph565[k_wt[idx].c_viz];
        out->c_far  = k_ph565[k_wt[idx].c_far];
        return;
    }

    /* Classic palettes 0..11 or custom user palettes: derive rich colored 3-stop sky
     * and spread 5 foreground layers across the saturated mid-high palette stops. */
    out->bd_top = rgb565_scale(raw_palette_sample(palette_id, 72), 112u);
    out->bd_mid = rgb565_scale(raw_palette_sample(palette_id, 128), 148u);
    out->bd_bot = rgb565_scale(raw_palette_sample(palette_id, 44), 92u);
    out->c_far  = raw_palette_sample(palette_id, 88);
    out->c_mid  = raw_palette_sample(palette_id, 136);
    out->c_bg   = raw_palette_sample(palette_id, 172);
    out->c_viz  = raw_palette_sample(palette_id, 204);
    out->c_main = raw_palette_sample(palette_id, 234);
}

void viz_palettes_tick(uint8_t target_palette_id, bool instant) {
    if (target_palette_id >= g_palette_count) target_palette_id %= g_palette_count;
    const viz_palette_t *dst = &g_palettes[target_palette_id];
    viz_world_colors_t dst_w;
    raw_world_colors(target_palette_id, &dst_w);

    if (!g_fade_init || instant) {
        g_fade_init = true;
        g_fade_target = target_palette_id;
        g_fade_t = 255u;
        memcpy(g_fade_from_c, dst->colors, sizeof(g_fade_from_c));
        memcpy(g_fade_cur_c,  dst->colors, sizeof(g_fade_cur_c));
        g_fade_from_w = dst_w;
        g_fade_cur_w  = dst_w;
        return;
    }

    if (target_palette_id != g_fade_target) {
        /* Retarget seamlessly from the current mid-fade colors (zero jump on rapid switching) */
        memcpy(g_fade_from_c, g_fade_cur_c, sizeof(g_fade_from_c));
        g_fade_from_w = g_fade_cur_w;
        g_fade_target = target_palette_id;
        g_fade_t = 0u;
    }

    if (g_fade_t < 255u) {
        /* ~0.4s snappy smooth eased crossfade at 60 fps (+10 per frame -> 26 frames) */
        uint16_t nt = (uint16_t)g_fade_t + 10u;
        if (nt >= 255u) {
            g_fade_t = 255u;
            memcpy(g_fade_cur_c, dst->colors, sizeof(g_fade_cur_c));
            g_fade_cur_w = dst_w;
        } else {
            g_fade_t = (uint8_t)nt;
            uint32_t t = g_fade_t;
            /* Soft S-curve (50% smoothstep + 50% linear) so frame 1 moves smoothly without a flat stall */
            uint32_t ss = (t * t * (765u - 2u * t)) / (255u * 255u);
            uint8_t s = (uint8_t)((ss + t) >> 1);
            for (uint8_t i = 0; i < VIZ_PALETTE_SIZE; i++) {
                g_fade_cur_c[i] = rgb565_lerp(g_fade_from_c[i], dst->colors[i], s);
            }
            g_fade_cur_w.bd_top = rgb565_lerp(g_fade_from_w.bd_top, dst_w.bd_top, s);
            g_fade_cur_w.bd_mid = rgb565_lerp(g_fade_from_w.bd_mid, dst_w.bd_mid, s);
            g_fade_cur_w.bd_bot = rgb565_lerp(g_fade_from_w.bd_bot, dst_w.bd_bot, s);
            g_fade_cur_w.c_main = rgb565_lerp(g_fade_from_w.c_main, dst_w.c_main, s);
            g_fade_cur_w.c_bg   = rgb565_lerp(g_fade_from_w.c_bg,   dst_w.c_bg,   s);
            g_fade_cur_w.c_mid  = rgb565_lerp(g_fade_from_w.c_mid,  dst_w.c_mid,  s);
            g_fade_cur_w.c_viz  = rgb565_lerp(g_fade_from_w.c_viz,  dst_w.c_viz,  s);
            g_fade_cur_w.c_far  = rgb565_lerp(g_fade_from_w.c_far,  dst_w.c_far,  s);
        }
    }
}

void viz_palette_world_colors(uint8_t palette_id, viz_world_colors_t *out) {
    if (!out) return;
    if (palette_id >= g_palette_count) palette_id %= g_palette_count;
    if (g_fade_init && palette_id == g_fade_target && g_fade_t < 255u) {
        *out = g_fade_cur_w;
        return;
    }
    raw_world_colors(palette_id, out);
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
    if (palette_id >= g_palette_count) palette_id %= g_palette_count;
    if (g_fade_init && palette_id == g_fade_target && g_fade_t < 255u) {
        uint8_t idx0 = (uint8_t)(index_0_255 >> 4);
        uint8_t idx1 = (idx0 < 15u) ? (uint8_t)(idx0 + 1u) : 15u;
        uint8_t frac = (uint8_t)((index_0_255 & 0x0Fu) << 4);
        return rgb565_lerp(g_fade_cur_c[idx0], g_fade_cur_c[idx1], frac);
    }
    return raw_palette_sample(palette_id, index_0_255);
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
