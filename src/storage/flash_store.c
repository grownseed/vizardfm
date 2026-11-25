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
    cfg->version = 1;
    cfg->has_wifi = 0;
    cfg->globals.tft_brightness  = 220;
    cfg->globals.sync_delay_ms   = 0;
    cfg->globals.fft_smoothing   = 128;
    cfg->globals.auto_cycle_bars = 4;
    cfg->globals.master_gain     = 128;
    cfg->globals.preferred_mode  = 0; /* Auto */
}

bool flash_store_load_config(fm1_stored_config_t *cfg) {
    if (!cfg) return false;
    fm1_stored_config_t tmp;
    if (!hal_flash_read(HAL_FLASH_PART_CONFIG, 0, &tmp, sizeof(tmp))) {
        flash_store_default_config(cfg);
        return false;
    }
    if (tmp.magic != FLASH_CFG_MAGIC || tmp.version != 1) {
        flash_store_default_config(cfg);
        return false;
    }
    uint16_t expected = viz_crc16((const uint8_t *)&tmp, offsetof(fm1_stored_config_t, crc16));
    if (expected != tmp.crc16) {
        flash_store_default_config(cfg);
        return false;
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
    tmp.version = 1;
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
