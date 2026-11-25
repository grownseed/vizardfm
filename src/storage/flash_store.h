#ifndef FM1_FLASH_STORE_H
#define FM1_FLASH_STORE_H

#include <stdint.h>
#include <stdbool.h>
#include "../core/viz_frame.h"

#define FLASH_WIFI_SSID_MAX 33u
#define FLASH_WIFI_PASS_MAX 65u

typedef struct {
    uint32_t         magic;    /* 'FM1C' = 0x43314D46 */
    uint8_t          version;  /* 1 */
    uint8_t          has_wifi; /* 1 if valid STA credentials stored */
    char             wifi_ssid[FLASH_WIFI_SSID_MAX];
    char             wifi_pass[FLASH_WIFI_PASS_MAX];
    viz_global_cfg_t globals;
    uint16_t         crc16;
} fm1_stored_config_t;

void flash_store_default_config(fm1_stored_config_t *cfg);
bool flash_store_load_config(fm1_stored_config_t *cfg);
bool flash_store_save_config(const fm1_stored_config_t *cfg);
bool flash_store_save_wifi_creds(const char *ssid, const char *pass);

bool flash_store_load_preset(uint8_t slot, viz_user_preset_t *out);
bool flash_store_save_preset(const viz_user_preset_t *preset);
bool flash_store_snapshot_frame(uint8_t slot, const viz_frame_t *frame, const char *name);
void flash_store_seed_factory_presets(void);

#endif /* FM1_FLASH_STORE_H */
