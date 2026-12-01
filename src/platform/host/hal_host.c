#define _POSIX_C_SOURCE 200809L
#include "hal_host.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static hal_host_state_t g_host;
static bool             g_initialized = false;

static void ensure_init(void) {
    if (!g_initialized) {
        hal_host_reset();
    }
}

hal_host_state_t *hal_host_state(void) {
    ensure_init();
    return &g_host;
}

void hal_host_reset(void) {
    memset(&g_host, 0, sizeof(g_host));
    g_host.battery_pct = 87;
    g_host.vbus_present = true;
    g_host.display_brightness = 220;
    g_host.sta_should_succeed = true;
    memset(g_host.flash_config,  0xFF, sizeof(g_host.flash_config));
    memset(g_host.flash_presets, 0xFF, sizeof(g_host.flash_presets));
    snprintf(g_host.wifi_ip, sizeof(g_host.wifi_ip), "%s", FM1_VIZ_SOFTAP_IP);
    g_initialized = true;
}

uint32_t hal_millis(void) {
    ensure_init();
    if (g_host.use_sim_time) {
        return g_host.sim_time_ms;
    }
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)(ts.tv_sec * 1000u + ts.tv_nsec / 1000000u);
}

void hal_sleep_ms(uint32_t ms) {
    ensure_init();
    if (g_host.use_sim_time) {
        g_host.sim_time_ms += ms;
        return;
    }
    struct timespec req = { (time_t)(ms / 1000u), (long)((ms % 1000u) * 1000000L) };
    nanosleep(&req, NULL);
}

bool hal_usb_vbus_present(void) {
    ensure_init();
    return g_host.vbus_present;
}

uint8_t hal_battery_percent(void) {
    ensure_init();
    return g_host.battery_pct;
}

void hal_log(const char *tag, const char *fmt, ...) {
    va_list ap;
    fprintf(stderr, "[%s] ", tag ? tag : "FM1");
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
}

bool hal_display_init(void) {
    ensure_init();
    return true;
}

void hal_display_set_brightness(uint8_t level) {
    ensure_init();
    g_host.display_brightness = level;
}

void hal_display_flush(const uint16_t *fb_rgb565, uint16_t x, uint16_t y, uint16_t w, uint16_t h) {
    ensure_init();
    if (fb_rgb565 && w > 0 && h > 0) {
        if (x == 0 && y == 0 && w == VIZ_DISP_WIDTH && h == VIZ_DISP_HEIGHT) {
            memcpy(g_host.framebuffer, fb_rgb565, sizeof(g_host.framebuffer));
        } else {
            for (uint16_t r = 0; r < h && (uint32_t)(y + r) < VIZ_DISP_HEIGHT; r++) {
                uint16_t cw = w;
                if ((uint32_t)x + cw > VIZ_DISP_WIDTH) cw = (uint16_t)(VIZ_DISP_WIDTH - x);
                size_t off = (size_t)(y + r) * VIZ_DISP_WIDTH + x;
                memcpy(g_host.framebuffer + off, fb_rgb565 + off, (size_t)cw * sizeof(uint16_t));
            }
        }
    }
    g_host.display_flushes++;
}

void hal_display_sleep(bool enable) {
    ensure_init();
    if (enable) g_host.display_brightness = 0;
}

bool hal_input_init(void) {
    ensure_init();
    return true;
}

void hal_input_poll(hal_input_state_t *out) {
    ensure_init();
    if (out) {
        *out = g_host.next_input;
        memset(g_host.next_input.encoder_delta, 0, sizeof(g_host.next_input.encoder_delta));
    }
}

void hal_led_set_button(fm1_button_id_t btn, fm1_led_color_t color) {
    ensure_init();
    if ((unsigned)btn < FM1_NUM_BUTTONS) {
        g_host.button_leds[btn] = color;
    }
}

void hal_led_set_key(uint8_t key_idx, uint8_t brightness) {
    ensure_init();
    if (key_idx < FM1_NUM_KEYS) {
        g_host.key_leds[key_idx] = brightness;
    }
}

void hal_led_commit(void) {
    ensure_init();
    g_host.led_commits++;
}

static uint8_t *flash_ptr(hal_flash_part_t part, size_t *cap) {
    ensure_init();
    if (part == HAL_FLASH_PART_CONFIG) {
        *cap = sizeof(g_host.flash_config);
        return g_host.flash_config;
    }
    *cap = sizeof(g_host.flash_presets);
    return g_host.flash_presets;
}

bool hal_flash_read(hal_flash_part_t part, uint32_t offset, void *buf, size_t len) {
    size_t cap = 0;
    uint8_t *base = flash_ptr(part, &cap);
    if (!buf || offset + len > cap) return false;
    memcpy(buf, base + offset, len);
    return true;
}

bool hal_flash_write(hal_flash_part_t part, uint32_t offset, const void *buf, size_t len) {
    size_t cap = 0;
    uint8_t *base = flash_ptr(part, &cap);
    if (!buf || offset + len > cap) return false;
    memcpy(base + offset, buf, len);
    return true;
}

bool hal_flash_erase(hal_flash_part_t part) {
    size_t cap = 0;
    uint8_t *base = flash_ptr(part, &cap);
    memset(base, 0xFF, cap);
    return true;
}

bool hal_usb_device_start(const char *product_string, hal_usb_midi_rx_cb_t midi_cb, void *ctx) {
    ensure_init();
    if (g_host.usb_host_active) return false; /* Mutually exclusive */
    g_host.usb_device_active = true;
    g_host.usb_dev_midi_cb = midi_cb;
    g_host.usb_dev_ctx = ctx;
    snprintf(g_host.usb_product, sizeof(g_host.usb_product), "%s", product_string ? product_string : "");
    return true;
}

void hal_usb_device_stop(void) {
    ensure_init();
    g_host.usb_device_active = false;
    g_host.usb_dev_midi_cb = NULL;
    g_host.usb_dev_ctx = NULL;
}

bool hal_usb_device_midi_send(const uint8_t *midi_bytes, size_t len) {
    ensure_init();
    if (!g_host.usb_device_active || !midi_bytes || len == 0) return false;
    size_t n = (len > sizeof(g_host.last_midi_tx)) ? sizeof(g_host.last_midi_tx) : len;
    memcpy(g_host.last_midi_tx, midi_bytes, n);
    g_host.last_midi_tx_len = n;
    g_host.midi_tx_count++;
    return true;
}

bool hal_usb_device_is_connected(void) {
    ensure_init();
    return g_host.usb_device_active && g_host.vbus_present;
}

bool hal_usb_host_start(hal_usb_audio_rx_cb_t audio_cb, hal_usb_midi_rx_cb_t midi_cb, void *ctx) {
    ensure_init();
    /* USB0 port is either Device or Host (Wi-Fi is decoupled and allowed concurrently) */
    if (g_host.usb_device_active) return false;
    g_host.usb_host_active = true;
    g_host.usb_host_audio_cb = audio_cb;
    g_host.usb_host_midi_cb = midi_cb;
    g_host.usb_host_ctx = ctx;
    return true;
}

void hal_usb_host_stop(void) {
    ensure_init();
    g_host.usb_host_active = false;
    g_host.usb_host_audio_cb = NULL;
    g_host.usb_host_midi_cb = NULL;
    g_host.usb_host_ctx = NULL;
}

bool hal_usb_host_is_attached(void) {
    ensure_init();
    return g_host.usb_host_active;
}

bool hal_usb_host_pc_detected(void) {
    ensure_init();
    if (!g_host.usb_drp_pc_detected) return false;
    g_host.usb_drp_pc_detected = false;
    return true;
}

void hal_usb_host_get_diag(char *buf, size_t buf_len) {
    if (!buf || !buf_len) return;
    ensure_init();
    snprintf(buf, buf_len, "USB HOST: %s\nHOST SIM AUDIO",
             g_host.usb_host_active ? "FM-1 A OK" : "WAITING DEV");
}

bool hal_audio_dac_init(uint32_t sample_rate) {
    ensure_init();
    (void)sample_rate;
    g_host.dac_active = true;
    return true;
}

void hal_audio_dac_write(const int16_t *pcm_stereo, size_t num_frames) {
    ensure_init();
    (void)pcm_stereo;
    if (g_host.dac_active) {
        g_host.dac_frames_written += (uint32_t)num_frames;
    }
}

void hal_audio_dac_deinit(void) {
    ensure_init();
    g_host.dac_active = false;
}

void hal_audio_set_thru(bool enable) {
    ensure_init();
    g_host.audio_thru = enable;
}

bool hal_audio_get_thru(void) {
    ensure_init();
    return g_host.audio_thru;
}

bool hal_wifi_power_off(void) {
    ensure_init();
    g_host.wifi_state = HAL_WIFI_OFF;
    g_host.wifi_err[0] = '\0';
    g_host.wifi_off_calls++;
    return true;
}

bool hal_wifi_start_sta(const char *ssid, const char *password, uint32_t timeout_ms) {
    ensure_init();
    (void)password;
    (void)timeout_ms;
    /* Sequential STA/AP: caller must power down previous Wi-Fi mode first */
    if (g_host.wifi_state == HAL_WIFI_SOFTAP_ACTIVE) return false;
    g_host.wifi_sta_calls++;
    if (!ssid || ssid[0] == '\0') {
        g_host.wifi_state = HAL_WIFI_STA_FAILED;
        snprintf(g_host.wifi_ip, sizeof(g_host.wifi_ip), "0.0.0.0");
        snprintf(g_host.wifi_err, sizeof(g_host.wifi_err), "NO SAVED SSID");
        return false;
    }
    snprintf(g_host.wifi_ssid, sizeof(g_host.wifi_ssid), "%s", ssid);
    if (g_host.sta_async_mode) {
        g_host.wifi_state = HAL_WIFI_STA_CONNECTING;
        snprintf(g_host.wifi_ip, sizeof(g_host.wifi_ip), "0.0.0.0");
        snprintf(g_host.wifi_err, sizeof(g_host.wifi_err), "SCAN CH 1/13");
        return true;
    }
    if (g_host.sta_should_succeed) {
        g_host.wifi_state = HAL_WIFI_STA_CONNECTED;
        snprintf(g_host.wifi_ip, sizeof(g_host.wifi_ip), "192.168.1.42");
        snprintf(g_host.wifi_err, sizeof(g_host.wifi_err), "OK CH6");
        return true;
    }
    g_host.wifi_state = HAL_WIFI_STA_FAILED;
    snprintf(g_host.wifi_ip, sizeof(g_host.wifi_ip), "0.0.0.0");
    if (g_host.wifi_err[0] == '\0') {
        snprintf(g_host.wifi_err, sizeof(g_host.wifi_err), "AP NOT FOUND");
    }
    return false;
}

bool hal_wifi_start_softap(const char *ssid, const char *ip_addr) {
    ensure_init();
    if (g_host.wifi_state == HAL_WIFI_STA_CONNECTED) return false;
    g_host.wifi_ap_calls++;
    g_host.wifi_state = HAL_WIFI_SOFTAP_ACTIVE;
    snprintf(g_host.wifi_ssid, sizeof(g_host.wifi_ssid), "%s", ssid ? ssid : FM1_VIZ_SOFTAP_SSID);
    snprintf(g_host.wifi_ip, sizeof(g_host.wifi_ip), "%s", ip_addr ? ip_addr : FM1_VIZ_SOFTAP_IP);
    return true;
}

hal_wifi_state_t hal_wifi_get_state(void) {
    ensure_init();
    return g_host.wifi_state;
}

bool hal_wifi_get_ip_str(char *buf, size_t buf_len) {
    ensure_init();
    if (!buf || buf_len == 0) return false;
    snprintf(buf, buf_len, "%s", g_host.wifi_ip);
    return true;
}

int8_t hal_wifi_get_rssi(void) {
    ensure_init();
    return (g_host.wifi_state == HAL_WIFI_STA_CONNECTED) ? -54 : 0;
}

bool hal_usb_ncm_is_ready(void) {
    ensure_init();
    return g_host.usb_ncm_ready || g_host.usb_device_active;
}

uint8_t hal_wifi_client_count(void) {
    ensure_init();
    return g_host.wifi_clients;
}

void hal_wifi_set_fast_beacon(bool fast) {
    ensure_init();
    g_host.wifi_fast_beacon = fast;
}

void hal_wifi_get_diag(char *buf, size_t buf_len) {
    if (!buf || !buf_len) return;
    ensure_init();
    if (g_host.wifi_state == HAL_WIFI_STA_FAILED) {
        snprintf(buf, buf_len, "STA ERR: %s", g_host.wifi_err[0] ? g_host.wifi_err : "FAILED");
    } else if (g_host.wifi_state == HAL_WIFI_STA_CONNECTING) {
        snprintf(buf, buf_len, "STA: %s", g_host.wifi_err[0] ? g_host.wifi_err : "CONNECTING...");
    } else {
        snprintf(buf, buf_len, "HOST SIM WIFI OK");
    }
}

void hal_wifi_get_err(char *buf, size_t buf_len) {
    if (!buf || !buf_len) return;
    ensure_init();
    snprintf(buf, buf_len, "%s", g_host.wifi_err);
}

void hal_ble_set_enabled(bool enable) {
    ensure_init();
    g_host.ble_enabled = enable;
    if (!enable) g_host.ble_connected = false;
}

bool hal_ble_is_enabled(void) {
    ensure_init();
    return g_host.ble_enabled;
}

bool hal_ble_is_connected(void) {
    ensure_init();
    return g_host.ble_enabled && g_host.ble_connected;
}

void hal_ble_set_fast_adv(bool fast) {
    ensure_init();
    g_host.ble_fast_adv = fast;
}

void hal_ble_get_name(char *buf, size_t buf_len) {
    if (!buf || !buf_len) return;
    snprintf(buf, buf_len, "VizardFM SIM");
}

bool hal_ble_midi_send(const uint8_t *midi_bytes, size_t len) {
    ensure_init();
    if (!g_host.ble_enabled || !g_host.ble_connected || !midi_bytes || len == 0u) return false;
    size_t n = (len > sizeof(g_host.last_ble_midi_tx)) ? sizeof(g_host.last_ble_midi_tx) : len;
    memcpy(g_host.last_ble_midi_tx, midi_bytes, n);
    g_host.last_ble_midi_tx_len = n;
    g_host.ble_midi_tx_count++;
    return true;
}
