#include "flash_store.h"
#include "../core/protocol.h"
#include "../hal/hal.h"
#include "../viz/palettes.h"
#include <string.h>
#include <stdio.h>

#define FLASH_CFG_MAGIC 0x43314D46u /* 'FM1C' */

void flash_store_default_config(fm1_stored_config_t *cfg) {
    memset(cfg, 0, sizeof(*cfg));
    cfg->magic = FLASH_CFG_MAGIC;
    cfg->version = 4;
    cfg->has_wifi = 0;
    cfg->globals.tft_brightness    = 220;
    cfg->globals.sync_delay_ms     = 0;
    cfg->globals.fft_smoothing     = 128;
    cfg->globals.auto_cycle_bars   = 4;
    cfg->globals.master_gain       = 128;
    cfg->globals.preferred_mode    = 0; /* Auto */
    cfg->globals.wifi_enabled      = 1;
    cfg->globals.ble_enabled       = 1;
    cfg->globals.wifi_usb_auto_off = 1;
    cfg->globals.audio_thru        = 0; /* Muted by default so FM-1 B doesn't double-play FM-1 A */
    cfg->globals.boot_preset_slot  = 0xFFu; /* Default Vizard Hat until user saves a look */
}

bool flash_store_load_config(fm1_stored_config_t *cfg) {
    if (!cfg) return false;
    fm1_stored_config_t tmp;
    if (!hal_flash_read(HAL_FLASH_PART_CONFIG, 0, &tmp, sizeof(tmp))) {
        flash_store_default_config(cfg);
        return false;
    }
    if (tmp.magic != FLASH_CFG_MAGIC || (tmp.version < 1 || tmp.version > 4)) {
        flash_store_default_config(cfg);
        return false;
    }
    if (tmp.version == 4) {
        uint16_t expected = viz_crc16((const uint8_t *)&tmp, offsetof(fm1_stored_config_t, crc16));
        if (expected != tmp.crc16) {
            flash_store_default_config(cfg);
            return false;
        }
    } else if (tmp.version == 3) {
        /* Migrate v3 -> v4 cleanly (preserve Wi-Fi creds + radio/audio toggles, default boot_preset_slot) */
        tmp.version = 4;
        tmp.globals.boot_preset_slot = 0xFFu;
    } else if (tmp.version == 2) {
        /* Migrate v2 -> v4 cleanly (preserve Wi-Fi creds + radio toggles, default audio_thru OFF) */
        tmp.version = 4;
        tmp.globals.audio_thru = 0;
        tmp.globals.boot_preset_slot = 0xFFu;
    } else {
        /* Migrate v1 -> v4 cleanly (preserve saved Wi-Fi SSID/password + globals) */
        tmp.version = 4;
        tmp.globals.wifi_enabled      = 1;
        tmp.globals.ble_enabled       = 1;
        tmp.globals.wifi_usb_auto_off = 1;
        tmp.globals.audio_thru        = 0;
        tmp.globals.boot_preset_slot  = 0xFFu;
    }
    tmp.wifi_ssid[FLASH_WIFI_SSID_MAX - 1] = '\0';
    tmp.wifi_pass[FLASH_WIFI_PASS_MAX - 1] = '\0';
    *cfg = tmp;
    return true;
}

bool flash_store_save_config(const fm1_stored_config_t *cfg) {
    if (!cfg) return false;
    fm1_stored_config_t tmp = *cfg;
    tmp.magic = FLASH_CFG_MAGIC;
    tmp.version = 4;
    tmp.crc16 = viz_crc16((const uint8_t *)&tmp, offsetof(fm1_stored_config_t, crc16));
    if (!hal_flash_erase(HAL_FLASH_PART_CONFIG)) return false;
    return hal_flash_write(HAL_FLASH_PART_CONFIG, 0, &tmp, sizeof(tmp));
}

bool flash_store_save_wifi_creds(const char *ssid, const char *pass) {
    if (!ssid || ssid[0] == '\0') return false;
    fm1_stored_config_t cfg;
    flash_store_load_config(&cfg);
    cfg.has_wifi = 1;
    snprintf(cfg.wifi_ssid, sizeof(cfg.wifi_ssid), "%s", ssid);
    snprintf(cfg.wifi_pass, sizeof(cfg.wifi_pass), "%s", pass ? pass : "");
    return flash_store_save_config(&cfg);
}

bool flash_store_load_preset(uint8_t slot, viz_user_preset_t *out) {
    if (!out || slot >= VIZ_MAX_USER_PRESETS) return false;
    viz_user_preset_t tmp;
    uint32_t off = (uint32_t)slot * (uint32_t)sizeof(viz_user_preset_t);
    if (!hal_flash_read(HAL_FLASH_PART_PRESETS, off, &tmp, sizeof(tmp))) {
        return false;
    }
    if (tmp.magic != VIZ_USER_PRESET_MAGIC || tmp.version != 1) {
        return false;
    }
    uint16_t expected = viz_crc16((const uint8_t *)&tmp, sizeof(tmp) - 2u);
    if (expected != tmp.crc16) {
        return false;
    }
    tmp.name[sizeof(tmp.name) - 1] = '\0';
    *out = tmp;
    return true;
}

bool flash_store_save_preset(const viz_user_preset_t *preset) {
    if (!preset || preset->slot_id >= VIZ_MAX_USER_PRESETS) return false;

    /* Read-modify-write the 4KB preset sector safely (24 * 128B = 3072 bytes) */
    static uint8_t sector_buf[VIZ_MAX_USER_PRESETS * sizeof(viz_user_preset_t)];
    if (!hal_flash_read(HAL_FLASH_PART_PRESETS, 0, sector_buf, sizeof(sector_buf))) {
        memset(sector_buf, 0xFF, sizeof(sector_buf));
    }

    viz_user_preset_t tmp = *preset;
    tmp.magic = VIZ_USER_PRESET_MAGIC;
    tmp.version = 1;
    tmp.crc16 = viz_crc16((const uint8_t *)&tmp, sizeof(tmp) - 2u);
    memcpy(sector_buf + (size_t)tmp.slot_id * sizeof(tmp), &tmp, sizeof(tmp));

    if (!hal_flash_erase(HAL_FLASH_PART_PRESETS)) return false;
    return hal_flash_write(HAL_FLASH_PART_PRESETS, 0, sector_buf, sizeof(sector_buf));
}

bool flash_store_snapshot_frame(uint8_t slot, const viz_frame_t *frame, const char *name) {
    if (!frame || slot >= VIZ_MAX_USER_PRESETS) return false;
    viz_user_preset_t p;
    memset(&p, 0, sizeof(p));
    p.magic = VIZ_USER_PRESET_MAGIC;
    p.version = 1;
    p.slot_id = slot;
    p.scene_id = frame->scene_id;
    p.palette_id = frame->palette_id;
    memcpy(p.params, frame->params, sizeof(p.params));
    p.flags = frame->flags;
    p.lfo_rate = 64;
    p.lfo_depth = 96;
    p.lfo_target_mask = 0x05;
    const viz_palette_t *pal = viz_palette_get(frame->palette_id);
    memcpy(p.custom_pal, pal->colors, sizeof(p.custom_pal));
    snprintf(p.name, sizeof(p.name), "%s", name ? name : "SNAPSHOT");
    return flash_store_save_preset(&p);
}

/* Pre-populate empty flash slots 0..11 with curated Horizon, Zenith & Talking Head factory presets */
void flash_store_seed_factory_presets(void) {
    static const struct {
        const char *name;
        uint8_t scene_id;
        uint8_t palette_id;
        uint8_t params[8];
        uint8_t flags;
    } k_factory[VIZ_FACTORY_PRESETS] = {
        /* Horizon World (0..5): K1:Main K2:BG K3:Land K4:Sky K5:Viz K6:Speed K7:Opac K8:Zoom (128=100%) */
        { "OUTRUN CRUISE",  VIZ_SCENE_HORIZON,      20, {  38,  38,  42,  42, 100, 128, 216, 128 }, VIZ_FLAG_FX_TRAILS | VIZ_FLAG_BEAT_PUNCH },
        { "RAINY GROOVE",   VIZ_SCENE_HORIZON,      13, {  64,  64,  71,  71,  42, 112, 216, 128 }, VIZ_FLAG_FX_TRAILS | VIZ_FLAG_BEAT_PUNCH },
        { "DIRTBIKE SNOW",  VIZ_SCENE_HORIZON,      14, { 141, 141,  42, 156, 185, 144, 200, 128 }, VIZ_FLAG_FX_TRAILS | VIZ_FLAG_BEAT_PUNCH },
        { "NEON MOTORBIKE", VIZ_SCENE_HORIZON,      24, { 115, 115,  71, 128, 156, 168, 200, 128 }, VIZ_FLAG_FX_TRAILS | VIZ_FLAG_BEAT_PUNCH },
        { "CLOUD & DROPS",  VIZ_SCENE_HORIZON,      21, { 192, 166, 156, 242, 242, 112, 208, 128 }, VIZ_FLAG_FX_TRAILS | VIZ_FLAG_BEAT_PUNCH },
        { "ALIEN BREAKBOT", VIZ_SCENE_HORIZON,      26, { 243, 218, 185, 185, 242, 128, 192, 128 }, VIZ_FLAG_FX_TRAILS | VIZ_FLAG_LFO_DRIFT  },
        /* Zenith World (6..8): K1:Main K2:BG K3:Tropo K4:Ground K5:Viz K6:Speed K7:Opac K8:Zoom (128=100%) */
        { "STARFIGHTER",    VIZ_SCENE_ZENITH,       20, {  42,  71, 156, 128,  99, 144, 216, 128 }, VIZ_FLAG_FX_TRAILS | VIZ_FLAG_BEAT_PUNCH },
        { "PIGGY CLOUDS",   VIZ_SCENE_ZENITH,       21, { 185, 185,  71,  71, 156, 112, 208, 128 }, VIZ_FLAG_FX_TRAILS | VIZ_FLAG_BEAT_PUNCH },
        { "MATRIX LIFE",    VIZ_SCENE_ZENITH,       12, { 213, 242, 128, 242, 242, 128, 200, 128 }, VIZ_FLAG_FX_TRAILS | VIZ_FLAG_BEAT_PUNCH },
        /* Talking Head (9..11): K1:Host K2:Desk K3:AdScreen K4:Backdrop K5:Atmo K6:Speed K7:Opac K8:Zoom */
        { "LATE NIGHT",     VIZ_SCENE_TALKING_HEAD, 14, {  42,  42,  71, 128,  42, 128, 200, 128 }, VIZ_FLAG_FX_TRAILS | VIZ_FLAG_BEAT_PUNCH },
        { "CLOWN SHOW",     VIZ_SCENE_TALKING_HEAD, 20, { 156, 128,  42,  42, 128, 144, 216, 128 }, VIZ_FLAG_FX_TRAILS | VIZ_FLAG_BEAT_PUNCH },
        { "CYBER BOT",      VIZ_SCENE_TALKING_HEAD, 12, { 128, 213,  99, 242, 156, 136, 210, 128 }, VIZ_FLAG_FX_TRAILS | VIZ_FLAG_BEAT_PUNCH },
    };

    /* Read preset sector once, populate all empty factory slots in RAM, and erase/write at most once */
    static uint8_t sector_buf[VIZ_MAX_USER_PRESETS * sizeof(viz_user_preset_t)];
    if (!hal_flash_read(HAL_FLASH_PART_PRESETS, 0, sector_buf, sizeof(sector_buf))) {
        memset(sector_buf, 0xFF, sizeof(sector_buf));
    }

    bool dirty = false;
    for (uint8_t i = 0; i < VIZ_FACTORY_PRESETS; i++) {
        viz_user_preset_t existing;
        memcpy(&existing, sector_buf + (size_t)i * sizeof(existing), sizeof(existing));
        if (existing.magic == VIZ_USER_PRESET_MAGIC && existing.version == 1 &&
            viz_crc16((const uint8_t *)&existing, sizeof(existing) - 2u) == existing.crc16) {
            continue; /* Never overwrite valid user or existing factory presets */
        }

        viz_user_preset_t p;
        memset(&p, 0, sizeof(p));
        p.magic      = VIZ_USER_PRESET_MAGIC;
        p.version    = 1;
        p.slot_id    = i;
        p.scene_id   = k_factory[i].scene_id;
        p.palette_id = k_factory[i].palette_id;
        memcpy(p.params, k_factory[i].params, sizeof(p.params));
        p.flags      = k_factory[i].flags;
        p.lfo_rate   = 64;
        p.lfo_depth  = 96;
        p.lfo_target_mask = 0x05;
        const viz_palette_t *pal = viz_palette_get(p.palette_id);
        memcpy(p.custom_pal, pal->colors, sizeof(p.custom_pal));
        snprintf(p.name, sizeof(p.name), "%s", k_factory[i].name);
        p.crc16 = viz_crc16((const uint8_t *)&p, sizeof(p) - 2u);
        memcpy(sector_buf + (size_t)i * sizeof(p), &p, sizeof(p));
        dirty = true;
    }

    if (dirty && hal_flash_erase(HAL_FLASH_PART_PRESETS)) {
        hal_flash_write(HAL_FLASH_PART_PRESETS, 0, sector_buf, sizeof(sector_buf));
    }
}
