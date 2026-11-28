#include "scene.h"
#include "scenes/scene_common.h"

/* Central registry of modular visual scene engines (see src/viz/scenes/) */
static const viz_scene_t *const k_scenes[] = {
    &g_scene_logo,
    &g_scene_eyesy,
    &g_scene_scope,
    &g_scene_atari,
    &g_scene_lzx,
    &g_scene_dx7,
    &g_scene_horizon,
    &g_scene_zenith,
    &g_scene_talking_head,
    &g_scene_preview
};

uint8_t viz_scenes_count(void) {
    return (uint8_t)(sizeof(k_scenes) / sizeof(k_scenes[0]));
}

const viz_scene_t *viz_scene_get(uint8_t scene_id) {
    uint8_t n = viz_scenes_count();
    return k_scenes[scene_id % n];
}

void viz_scenes_init_all(void) {
    uint8_t n = viz_scenes_count();
    for (uint8_t i = 0; i < n; i++) {
        if (k_scenes[i]->init) k_scenes[i]->init();
    }
}
