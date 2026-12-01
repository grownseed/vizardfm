#ifndef FM1_HAL_H
#define FM1_HAL_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "../core/config.h"

/* ================= System / Timing / Power ================= */
uint32_t hal_millis(void);
void     hal_sleep_ms(uint32_t ms);
bool     hal_usb_vbus_present(void);     /* Reads USB-C VBUS sense pin (0V vs 5V) */
uint8_t  hal_battery_percent(void);      /* LiPo fuel gauge estimate 0..100% */
void     hal_log(const char *tag, const char *fmt, ...);

/* ================= Display (240x240 RGB565 ST7789 SPI TFT) ================= */
bool     hal_display_init(void);
void     hal_display_set_brightness(uint8_t level); /* 0..255 PWM backlight */
void     hal_display_flush(const uint16_t *fb_rgb565, uint16_t x, uint16_t y, uint16_t w, uint16_t h);
void     hal_display_sleep(bool enable);

/* ================= Controls & LEDs ================= */
typedef enum {
    ENC_PRESETS = 0,
    ENC_ALGORITHM,
    ENC_SELECT,
    ENC_KNOB1,
    ENC_KNOB2,
    ENC_KNOB3,
    ENC_KNOB4
} fm1_encoder_id_t;

typedef enum {
    BTN_FX = 0,
    BTN_ENV,
    BTN_LFO,
    BTN_ARP,
    BTN_SEQ,
    BTN_PLAY,
    BTN_REC,
    BTN_EDIT,
    BTN_SAVE,
    BTN_HOME,
    BTN_GLO,
    BTN_OCT_MINUS,
    BTN_OCT_PLUS,
    BTN_TEMPO_AUX
} fm1_button_id_t;

typedef struct {
    int8_t   encoder_delta[FM1_NUM_ENCODERS]; /* Relative detent delta since last poll */
    uint8_t  master_pot;                      /* 0..255 raw ADC reading */
    uint16_t buttons_state;                   /* Bitmask of 14 function/octave buttons */
    uint32_t keys_state;                      /* Bitmask of 27 silicone keys (F3..G5) */
} hal_input_state_t;

bool     hal_input_init(void);
void     hal_input_poll(hal_input_state_t *out);

typedef enum {
    LED_OFF = 0,
    LED_DIM,
    LED_ON,
    LED_RED,
    LED_GREEN,
    LED_AMBER
} fm1_led_color_t;

void     hal_led_set_button(fm1_button_id_t btn, fm1_led_color_t color);
void     hal_led_set_key(uint8_t key_idx, uint8_t brightness); /* 0..255 */
void     hal_led_commit(void);

/* ================= Flash Storage Partitions ================= */
typedef enum {
    HAL_FLASH_PART_CONFIG  = 0,  /* Wi-Fi creds + global settings (4 KB sector) */
    HAL_FLASH_PART_PRESETS = 1   /* User presets partition (24 x 128B = 3 KB + header) */
} hal_flash_part_t;

bool     hal_flash_read(hal_flash_part_t part, uint32_t offset, void *buf, size_t len);
bool     hal_flash_write(hal_flash_part_t part, uint32_t offset, const void *buf, size_t len);
bool     hal_flash_erase(hal_flash_part_t part);

/* ================= USB (Mutually Exclusive Device vs Host) ================= */
typedef void (*hal_usb_midi_rx_cb_t)(const uint8_t *midi_bytes, size_t len, void *ctx);
typedef void (*hal_usb_audio_rx_cb_t)(const int16_t *pcm_stereo, size_t num_frames, void *ctx);

bool     hal_usb_device_start(const char *product_string, hal_usb_midi_rx_cb_t midi_cb, void *ctx);
void     hal_usb_device_stop(void);
bool     hal_usb_device_midi_send(const uint8_t *midi_bytes, size_t len);
bool     hal_usb_device_is_connected(void);
bool     hal_usb_ncm_is_ready(void);     /* True when wired USB CDC-NCM Ethernet (192.168.7.1) is up */

/* Mode 1: Software-forced USB Host without 5V VBUS boost (wl82 usb_host_mount) */
bool     hal_usb_host_start(hal_usb_audio_rx_cb_t audio_cb, hal_usb_midi_rx_cb_t midi_cb, void *ctx);
void     hal_usb_host_stop(void);
bool     hal_usb_host_is_attached(void);
bool     hal_usb_host_pc_detected(void); /* Consumes latch when idle-Host DRP detects a PC host */
void     hal_usb_host_get_diag(char *buf, size_t buf_len);

/* ================= Audio Output (Optional CS4344 I2S DAC pass-through) ================= */
bool     hal_audio_dac_init(uint32_t sample_rate);
void     hal_audio_dac_write(const int16_t *pcm_stereo, size_t num_frames);
void     hal_audio_dac_deinit(void);
void     hal_audio_set_thru(bool enable);
bool     hal_audio_get_thru(void);

/* ================= Wi-Fi (Sequential STA / SoftAP — NEVER concurrent) ================= */
typedef enum {
    HAL_WIFI_OFF = 0,
    HAL_WIFI_STA_CONNECTING,
    HAL_WIFI_STA_CONNECTED,
    HAL_WIFI_SOFTAP_ACTIVE,
    HAL_WIFI_STA_FAILED
} hal_wifi_state_t;

bool             hal_wifi_power_off(void);
bool             hal_wifi_start_sta(const char *ssid, const char *password, uint32_t timeout_ms);
bool             hal_wifi_start_softap(const char *ssid, const char *ip_addr);
hal_wifi_state_t hal_wifi_get_state(void);
bool             hal_wifi_get_ip_str(char *buf, size_t buf_len);
int8_t           hal_wifi_get_rssi(void);
uint8_t          hal_wifi_client_count(void);
void             hal_wifi_set_fast_beacon(bool fast);
void             hal_wifi_get_diag(char *buf, size_t buf_len);
void             hal_wifi_get_err(char *buf, size_t buf_len);

/* ================= BLE-MIDI Peripheral ================= */
void             hal_ble_set_enabled(bool enable);
bool             hal_ble_is_enabled(void);
bool             hal_ble_is_connected(void);
void             hal_ble_set_fast_adv(bool fast);
void             hal_ble_get_name(char *buf, size_t buf_len);
bool             hal_ble_midi_send(const uint8_t *midi_bytes, size_t len);

#endif /* FM1_HAL_H */
