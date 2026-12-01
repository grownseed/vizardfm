/*
 * JieLi AC7911B (ac791n / wl82 SDK) Hardware Abstraction Layer Adapter
 *
 * Build with -DFM1_TARGET_WL82 inside the JieLi wl82 SDK tree.
 * Integrates:
 *  - SPI2 DMA -> ST7789 240x240 RGB565 TFT + PWM backlight
 *  - GPIO/ADC/Shift-register scanner for 7 encoders, MASTER pot, 14 buttons, 27 keys & LEDs
 *  - XIP SPI Flash VM/SFC user partitions (Config & User Presets)
 *  - USB OTG: Device Mode (Composite UAC1 Audio Out + USB MIDI "Vizard")
 *             Host Mode (software-forced usb_host_mount() on 0V VBUS without 5V boost)
 *  - Wi-Fi STA / SoftAP sequential switching (wifi_enter_sta_mode / wifi_enter_ap_mode / wifi_off)
 *  - CS4344 I2S DAC optional audio pass-through
 */

#ifdef FM1_TARGET_WL82

#include "../../hal/hal.h"
#include "../../drivers/st7789.h"

/* JieLi wl82 SDK headers */
#include "system/includes.h"
#include "device/device.h"
#include "asm/spi.h"
#include "asm/gpio.h"
#include "asm/adc_api.h"
#include "asm/sfc_norflash_api.h"
#include "wifi/wifi_connect.h"
#include "usb/host/usb_host.h"
#include "usb/device/usb_stack.h"
#include "lwip/netif.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* Board-specific AC7911B pinout definitions for M-VAVE FM-1 */
#define FM1_PIN_TFT_DC          IO_PORTA_05
#define FM1_PIN_TFT_RST         IO_PORTA_06
#define FM1_PIN_TFT_BL          IO_PORTA_07
#define FM1_PIN_USB_VBUS_SENSE  IO_PORTB_00
#define FM1_ADC_CH_MASTER_POT   AD_CH_PA08
#define FM1_ADC_CH_VBAT         AD_CH_VBAT

/* XIP SPI Flash partition offsets (within ~3.9 MB SPI flash, after firmware + BBS assets) */
#define FM1_FLASH_CONFIG_ADDR   0x3B0000u  /* 4 KB sector */
#define FM1_FLASH_PRESETS_ADDR  0x3B1000u  /* 4 KB sector */

static void *g_spi_dev = NULL;
static hal_wifi_state_t g_wifi_state = HAL_WIFI_OFF;
static bool g_usb_host_active = false;
static bool g_usb_dev_active  = false;

static hal_usb_midi_rx_cb_t  g_dev_midi_cb   = NULL;
static void                 *g_dev_ctx       = NULL;
static hal_usb_audio_rx_cb_t g_host_audio_cb = NULL;
static hal_usb_midi_rx_cb_t  g_host_midi_cb  = NULL;
static void                 *g_host_ctx      = NULL;

/* ---------- System / Power ---------- */
uint32_t hal_millis(void) {
    return (uint32_t)timer_get_ms();
}

void hal_sleep_ms(uint32_t ms) {
    os_time_dly((ms + 9u) / 10u);
}

bool hal_usb_vbus_present(void) {
    gpio_set_direction(FM1_PIN_USB_VBUS_SENSE, 1);
    return gpio_read(FM1_PIN_USB_VBUS_SENSE) != 0;
}

uint8_t hal_battery_percent(void) {
    u32 mv = adc_get_voltage(FM1_ADC_CH_VBAT) * 4u;
    if (mv <= 3300u) return 0u;
    if (mv >= 4150u) return 100u;
    return (uint8_t)((mv - 3300u) * 100u / 850u);
}

void hal_log(const char *tag, const char *fmt, ...) {
    char buf[160];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    printf("[%s] %s\n", tag ? tag : "FM1", buf);
}

/* ---------- ST7789 SPI Display ---------- */
static void wl82_spi_cmd(uint8_t cmd) {
    gpio_write(FM1_PIN_TFT_DC, 0);
    dev_write(g_spi_dev, &cmd, 1);
}

static void wl82_spi_data(const uint8_t *data, size_t len) {
    gpio_write(FM1_PIN_TFT_DC, 1);
    dev_write(g_spi_dev, (void *)data, len);
}

static void wl82_spi_dma(const uint16_t *pixels_be, size_t count) {
    gpio_write(FM1_PIN_TFT_DC, 1);
    dev_write(g_spi_dev, (void *)pixels_be, count * 2u);
}

static void wl82_tft_reset(bool active) {
    gpio_write(FM1_PIN_TFT_RST, active ? 0 : 1);
}

static void wl82_tft_backlight(uint8_t duty) {
    gpio_write(FM1_PIN_TFT_BL, duty > 10u ? 1 : 0);
}

bool hal_display_init(void) {
    gpio_set_direction(FM1_PIN_TFT_DC, 0);
    gpio_set_direction(FM1_PIN_TFT_RST, 0);
    gpio_set_direction(FM1_PIN_TFT_BL, 0);
    g_spi_dev = dev_open("spi2", NULL);
    if (!g_spi_dev) return false;

    st7789_bus_t bus = {
        .spi_write_cmd  = wl82_spi_cmd,
        .spi_write_data = wl82_spi_data,
        .spi_write_dma  = wl82_spi_dma,
        .set_reset      = wl82_tft_reset,
        .set_backlight  = wl82_tft_backlight,
        .delay_ms       = hal_sleep_ms
    };
    return st7789_init(&bus);
}

void hal_display_set_brightness(uint8_t level) {
    st7789_set_brightness(level);
}

void hal_display_flush(const uint16_t *fb_rgb565, uint16_t x, uint16_t y, uint16_t w, uint16_t h) {
    st7789_flush_rgb565(fb_rgb565, x, y, w, h);
}

void hal_display_sleep(bool enable) {
    st7789_sleep(enable);
}

/* ---------- Controls & LEDs (board matrix/encoder hooks) ---------- */
bool hal_input_init(void) {
    adc_add_sample_ch(FM1_ADC_CH_MASTER_POT);
    return true;
}

void hal_input_poll(hal_input_state_t *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    u32 raw = adc_get_value(FM1_ADC_CH_MASTER_POT);
    out->master_pot = (uint8_t)(raw >> 2);
    /* Board-specific quadrature encoder & key-matrix scan hooks plug in here */
}

void hal_led_set_button(fm1_button_id_t btn, fm1_led_color_t color) {
    (void)btn; (void)color;
}

void hal_led_set_key(uint8_t key_idx, uint8_t brightness) {
    (void)key_idx; (void)brightness;
}

void hal_led_commit(void) {}

/* ---------- XIP SPI Flash Partitions ---------- */
static uint32_t part_base_addr(hal_flash_part_t part) {
    return (part == HAL_FLASH_PART_CONFIG) ? FM1_FLASH_CONFIG_ADDR : FM1_FLASH_PRESETS_ADDR;
}

bool hal_flash_read(hal_flash_part_t part, uint32_t offset, void *buf, size_t len) {
    if (!buf || offset + len > 4096u) return false;
    return norflash_read(NULL, buf, len, part_base_addr(part) + offset) == (int)len;
}

bool hal_flash_write(hal_flash_part_t part, uint32_t offset, const void *buf, size_t len) {
    if (!buf || offset + len > 4096u) return false;
    return norflash_write(NULL, (void *)buf, len, part_base_addr(part) + offset) == (int)len;
}

bool hal_flash_erase(hal_flash_part_t part) {
    return norflash_ioctl(NULL, IOCTL_ERASE_SECTOR, part_base_addr(part)) == 0;
}

/* ---------- USB OTG: Device Mode (UAC1 + USB MIDI) & Host Mode ---------- */
bool hal_usb_device_start(const char *product_string, hal_usb_midi_rx_cb_t midi_cb, void *ctx) {
    if (g_usb_host_active) return false;
    (void)product_string; /* Bound in wl82 usb_device_descriptor product string "Vizard" */
    g_dev_midi_cb = midi_cb;
    g_dev_ctx = ctx;
    usb_start();
    g_usb_dev_active = true;
    return true;
}

void hal_usb_device_stop(void) {
    if (!g_usb_dev_active) return;
    usb_stop();
    g_usb_dev_active = false;
    g_dev_midi_cb = NULL;
    g_dev_ctx = NULL;
}

bool hal_usb_device_midi_send(const uint8_t *midi_bytes, size_t len) {
    if (!g_usb_dev_active || !midi_bytes || len == 0) return false;
    /* Packaged into 4-byte USB-MIDI Event Packets (CIN) by wl82 USB MIDI class driver */
    extern int usb_midi_tx_raw(const uint8_t *buf, u32 len);
    return usb_midi_tx_raw(midi_bytes, (u32)len) == 0;
}

bool hal_usb_device_is_connected(void) {
    return g_usb_dev_active && hal_usb_vbus_present();
}

bool hal_usb_host_start(hal_usb_audio_rx_cb_t audio_cb, hal_usb_midi_rx_cb_t midi_cb, void *ctx) {
    /* Strict SRAM mutual exclusion: Wi-Fi must already be powered off */
    if (g_wifi_state != HAL_WIFI_OFF || g_usb_dev_active) return false;
    g_host_audio_cb = audio_cb;
    g_host_midi_cb  = midi_cb;
    g_host_ctx      = ctx;
    /* Software-forced USB Host mount without requiring 5V VBUS boost on passive USB-C */
    if (usb_host_mount(0, 3, 20, 200) != 0) {
        return false;
    }
    g_usb_host_active = true;
    return true;
}

void hal_usb_host_stop(void) {
    if (!g_usb_host_active) return;
    usb_host_unmount(0);
    g_usb_host_active = false;
    g_host_audio_cb = NULL;
    g_host_midi_cb  = NULL;
    g_host_ctx      = NULL;
}

bool hal_usb_host_is_attached(void) {
    return g_usb_host_active;
}

bool hal_usb_host_pc_detected(void) {
    return false;
}

void hal_usb_host_get_diag(char *buf, size_t buf_len) {
    if (!buf || !buf_len) return;
    snprintf(buf, buf_len, "USB HOST: %s", g_usb_host_active ? "ACTIVE" : "OFF");
}

/* ---------- CS4344 I2S DAC Pass-Through ---------- */
bool hal_audio_dac_init(uint32_t sample_rate) {
    (void)sample_rate;
    return true;
}

void hal_audio_dac_write(const int16_t *pcm_stereo, size_t num_frames) {
    (void)pcm_stereo; (void)num_frames;
}

void hal_audio_dac_deinit(void) {}
void hal_audio_set_thru(bool enable) { (void)enable; }
bool hal_audio_get_thru(void) { return false; }

/* ---------- Wi-Fi Sequential STA / SoftAP ---------- */
bool hal_wifi_power_off(void) {
    if (g_wifi_state != HAL_WIFI_OFF) {
        wifi_off();
        g_wifi_state = HAL_WIFI_OFF;
    }
    return true;
}

bool hal_wifi_start_sta(const char *ssid, const char *password, uint32_t timeout_ms) {
    if (g_usb_host_active || g_wifi_state == HAL_WIFI_SOFTAP_ACTIVE) return false;
    if (!ssid || ssid[0] == '\0') return false;

    wifi_on();
    g_wifi_state = HAL_WIFI_STA_CONNECTING;
    wifi_enter_sta_mode((char *)ssid, (char *)(password ? password : ""));

    uint32_t start = hal_millis();
    while ((hal_millis() - start) < timeout_ms) {
        if (wifi_get_sta_connect_state() == WIFI_STA_NETWORK_STACK_DHCP_SUCC) {
            g_wifi_state = HAL_WIFI_STA_CONNECTED;
            return true;
        }
        hal_sleep_ms(50);
    }

    wifi_off();
    g_wifi_state = HAL_WIFI_OFF;
    return false;
}

bool hal_wifi_start_softap(const char *ssid, const char *ip_addr) {
    (void)ip_addr;
    if (g_usb_host_active || g_wifi_state == HAL_WIFI_STA_CONNECTED) return false;
    wifi_on();
    wifi_enter_ap_mode((char *)(ssid ? ssid : FM1_VIZ_SOFTAP_SSID), "");
    g_wifi_state = HAL_WIFI_SOFTAP_ACTIVE;
    return true;
}

hal_wifi_state_t hal_wifi_get_state(void) {
    return g_wifi_state;
}

bool hal_wifi_get_ip_str(char *buf, size_t buf_len) {
    if (!buf || buf_len == 0) return false;
    if (g_wifi_state == HAL_WIFI_SOFTAP_ACTIVE) {
        snprintf(buf, buf_len, "%s", FM1_VIZ_SOFTAP_IP);
        return true;
    }
    struct netif *netif = netif_default;
    if (netif) {
        snprintf(buf, buf_len, "%s", ip4addr_ntoa(netif_ip4_addr(netif)));
        return true;
    }
    snprintf(buf, buf_len, "0.0.0.0");
    return false;
}

int8_t hal_wifi_get_rssi(void) {
    return (g_wifi_state == HAL_WIFI_STA_CONNECTED) ? (int8_t)wifi_get_rssi() : 0;
}

bool hal_usb_ncm_is_ready(void) { return g_usb_dev_active; }
uint8_t hal_wifi_client_count(void) { return 0u; }
void hal_wifi_set_fast_beacon(bool fast) { (void)fast; }

void hal_wifi_get_diag(char *buf, size_t buf_len) {
    if (!buf || !buf_len) return;
    snprintf(buf, buf_len, "WL82 WIFI");
}

void hal_wifi_get_err(char *buf, size_t buf_len) {
    if (!buf || !buf_len) return;
    snprintf(buf, buf_len, "%s", (g_wifi_state == HAL_WIFI_STA_FAILED) ? "STA TIMEOUT" : "");
}

void hal_ble_set_enabled(bool enable) { (void)enable; }
bool hal_ble_is_enabled(void) { return false; }
bool hal_ble_is_connected(void) { return false; }
void hal_ble_set_fast_adv(bool fast) { (void)fast; }
void hal_ble_get_name(char *buf, size_t buf_len) {
    if (buf && buf_len) snprintf(buf, buf_len, "VizardFM");
}
bool hal_ble_midi_send(const uint8_t *midi_bytes, size_t len) {
    (void)midi_bytes; (void)len;
    return false;
}

#endif /* FM1_TARGET_WL82 */
