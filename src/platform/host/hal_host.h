#ifndef FM1_HAL_HOST_H
#define FM1_HAL_HOST_H

#include "../../hal/hal.h"

/* Host test/simulation hooks for deterministic verification */
typedef struct {
    uint32_t         sim_time_ms;
    bool             use_sim_time;
    bool             vbus_present;
    uint8_t          battery_pct;
    uint8_t          display_brightness;
    uint32_t         display_flushes;
    uint16_t         framebuffer[VIZ_DISP_PIXELS];
    hal_input_state_t next_input;
    fm1_led_color_t  button_leds[FM1_NUM_BUTTONS];
    uint8_t          key_leds[FM1_NUM_KEYS];
    uint32_t         led_commits;

    /* USB capture */
    bool             usb_device_active;
    bool             usb_host_active;
    bool             usb_drp_pc_detected;
    char             usb_product[32];
    uint8_t          last_midi_tx[512];
    size_t           last_midi_tx_len;
    uint32_t         midi_tx_count;
    hal_usb_midi_rx_cb_t  usb_dev_midi_cb;
    void                 *usb_dev_ctx;
    hal_usb_audio_rx_cb_t usb_host_audio_cb;
    hal_usb_midi_rx_cb_t  usb_host_midi_cb;
    void                 *usb_host_ctx;

    /* Wi-Fi & BLE state */
    hal_wifi_state_t wifi_state;
    bool             sta_should_succeed;
    bool             sta_async_mode;
    char             wifi_ssid[33];
    char             wifi_ip[20];
    char             wifi_err[32];
    uint8_t          wifi_clients;
    bool             wifi_fast_beacon;
    uint32_t         wifi_off_calls;
    uint32_t         wifi_sta_calls;
    uint32_t         wifi_ap_calls;
    bool             usb_ncm_ready;
    bool             ble_enabled;
    bool             ble_connected;
    bool             ble_fast_adv;
    uint8_t          last_ble_midi_tx[256];
    size_t           last_ble_midi_tx_len;
    uint32_t         ble_midi_tx_count;

    /* Audio DAC pass-through capture */
    bool             dac_active;
    bool             audio_thru;
    uint32_t         dac_frames_written;

    /* Emulated SPI flash partitions (4KB each) */
    uint8_t          flash_config[4096];
    uint8_t          flash_presets[4096];

    /* Host Bench hook: replay boot splash from t=0 when /sim connects or user clicks Splash */
    bool             replay_splash_req;
} hal_host_state_t;

hal_host_state_t *hal_host_state(void);
void              hal_host_reset(void);

#endif /* FM1_HAL_HOST_H */
