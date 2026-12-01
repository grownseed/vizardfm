/*
 * Vizard Bare-Metal M-VAVE FM-1 Hardware Target (felucca-bsp, MPL-2.0)
 *
 * Implements Vizard's HAL (src/hal/hal.h) directly on verified M-VAVE FM-1
 * hardware drivers from hugelton/felucca-bsp:
 *   - 240x240 RGB565 ST7789 SPI1 LCD (fm1_lcd.h)
 *   - 10 kHz TIMER5 scan of 7 quadrature encoders, 14 buttons, 27 keys, 41 LEDs (fm1_input.h)
 *   - SARADC MASTER pot (PB6) & battery divider (PB1) (fm1_adc.h)
 *   - SPI NOR flash storage in FL_DATA_LO (0x097000 config, 0x098000 presets) (fm1_flash.h)
 *   - Composite USB Device ("Vizard": USB MIDI SysEx/CC + UAC1 Audio + M-UPGRADE OTA) (usb.c, ota.c)
 *   - Bare-metal USB MIDI Host (usb_host.c)
 *   - Double-buffered ALNK0 I2S CS4344 DAC audio output (fm1_audio.h)
 *   - 2-failed-boot watchdog UBOOT guard (.noinit) so broken builds always recover safely
 */

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdio.h>

/* ---- felucca-bsp compile-time configuration ---- */
#define FM1_CPU1                 1
#define FM1_CPU1_FALLBACK        1
#define FM1_CPU1_TIMEOUT_US      40000u
#define FM1_CPU1_USTACK_BYTES    4096
#define HALF_FRAMES              256u
#define FELUCCA_USB_MANUFACTURER "VizardFM"
#define FELUCCA_USB_PRODUCT      "VizardFM FM-1"
#ifndef FELUCCA_ID
#define FELUCCA_ID               "FM-1_5891"
#endif
#define FELUCCA_OTA              1
#define FELUCCA_SX_IN            2048u
#define SXQ                      128u
#define FELUCCA_CDC              0
#define FELUCCA_NCM              1
#define FELUCCA_NCM_TX_MAX       1518u
#define FELUCCA_UAC              1
#define FELUCCA_UAC_OUT          1
#define FELUCCA_UAC_48K          0
#define FELUCCA_USB_HOST         0
#define RING_PUBLISH()           __asm__ volatile("" ::: "memory")

/* Raw USB-MIDI RX ring fed from TIMER5 usb_poll() ISR -> drained in main loop */
#define VIZ_MIDI_RX_RING_N 512u
static volatile uint32_t g_midi_rx_ring[VIZ_MIDI_RX_RING_N];
static volatile uint32_t g_midi_rx_w, g_midi_rx_r;

static void vizard_bsp_midi_rx_pkt(uint32_t pkt) {
    if ((uint32_t)(g_midi_rx_w - g_midi_rx_r) < VIZ_MIDI_RX_RING_N) {
        g_midi_rx_ring[g_midi_rx_w & (VIZ_MIDI_RX_RING_N - 1u)] = pkt;
        RING_PUBLISH();
        g_midi_rx_w++;
    }
}
#define FELUCCA_MIDI_IN_RAW vizard_bsp_midi_rx_pkt

/* Monotonic ms counter (shared with USB host) and detected flash JEDEC ID.
 * Leave OTA_FLASH_ID() at its default (0) so bytes 24..26 of the 27-byte SysEx
 * identity reply stay NUL-padded for web flashers using trailing-NUL trimming
 * (e.g. thefirmwarehub.com's parseIdentity). */
static volatile uint32_t fm1_ms;
static uint32_t g_flash_jedec;

#include "fm1_time.h"
#include "fm1_sys.h"
#include "fm1_irq.h"
#include "fm1_guard.h"
#include "fm1_timer.h"
#include "fm1_input.h"
#include "fm1_adc.h"
#include "fm1_lcd.h"
#include "fm1_audio.h"
#include "fm1_flash.h"
#include "fm1_clock.h"
#include "fm1_cpu1.h"
#include "fm1_uart.h"
#include "fm1_ble.h"
#include "fm1_wifi.h"
#include "../../usb/midi_uart_parser.h"
#include "libc.c"
#include "usb.c"
#include "ota.c"
#include "vizard_usb_host.h"
#define FM1B_WIFI_AP 1
#include "wifi/fm1_wifi_wlc.h"
#include "wifi/wifi_crypto.c"
#include "wifi/wifi_sta.c"
#include "wifi/wifi_ap.c"
#include "wifi/wifi_ap_dhcp.c"
#include "wifi/wifi_ip.c"

#include "../../hal/hal.h"
#include "../../app/fm1_viz_app.h"
#include "../../net/usb_ncm_net.h"
#include "../../viz/gfx.h"

/* Linker symbols from vizard_fm1.ld */
extern uint32_t _data_start[], _data_end[], _data_load[], _bss_start[], _bss_end[];
extern uint32_t _rt_start[], _rt_end[], _rt_load[];

/* Boot safety guard surviving soft resets (drops to UBOOT after 2 failed boots) */
static volatile struct {
    uint32_t magic;
    uint32_t pending;
    uint32_t failed;
} g_boot_guard __attribute__((section(".noinit")));

static uint8_t  g_flash_ok;
static uint8_t  g_boots_ok;
static bool     g_display_ready = false;
static bool     g_input_ready   = false;
static bool     g_top_locked    = false;
static int32_t  g_cached_pot = 512;
static int32_t  g_batt_ema_x16 = 0;   /* 16x fixed-point EMA of FM1_ADC_BATT (500..620) */
static uint8_t  g_batt_pct = 100u;    /* Smoothed + hysteresis-stabilized battery % */
static uint32_t g_last_adc_ms = 0;
static uint32_t g_last_batt_ms = 0;

static fm1_viz_app_t g_vizard_app;

/* USB HAL callback bindings */
static hal_usb_midi_rx_cb_t  g_dev_midi_cb   = NULL;
static void                 *g_dev_ctx       = NULL;
static hal_usb_audio_rx_cb_t g_host_audio_cb = NULL;
static hal_usb_midi_rx_cb_t  g_host_midi_cb  = NULL;
static void                 *g_host_ctx      = NULL;
static bool                  g_usb_dev_on    = false;
static bool                  g_usb_host_on   = false;

/* ALNK0 double-buffered DMA audio ring (CS4344 headphone pass-through) */
#define VIZ_AUDIO_HALF_WORDS (HALF_FRAMES * FM1_AUDIO_CHANNELS)
#define VIZ_DAC_FIFO_N       1024u
static int32_t  g_alnk_buf[2u * VIZ_AUDIO_HALF_WORDS] __attribute__((aligned(4)));
static int16_t  g_dac_fifo[VIZ_DAC_FIFO_N * 2u];
static volatile uint32_t g_dac_w, g_dac_r;
static int16_t  g_fft_pcm_ring[1024u * 2u];
static volatile uint32_t g_fft_w, g_fft_r;
static volatile uint8_t  g_in_audio;
static volatile bool     g_audio_thru = false; /* Muted by default; toggleable in GLO -> AUDIO THRU */
static bool     g_dac_running = false;
static bool     g_host_dac_primed = false;
static uint32_t g_host_dac_pos_q16 = 0u;
static int16_t  g_host_dac_prev_l = 0, g_host_dac_prev_r = 0;

/* Called from TIMER5 2 kHz ISR when Host EP4 receives a 1 ms UAC1 ISO IN packet */
static void vizard_usb_host_push_pcm(int16_t l, int16_t r) {
    if ((uint32_t)(g_fft_w - g_fft_r) < 1024u) {
        uint32_t fidx = (g_fft_w & 1023u) * 2u;
        g_fft_pcm_ring[fidx]      = l;
        g_fft_pcm_ring[fidx + 1u] = r;
        g_fft_w++;
    }
    if ((uint32_t)(g_dac_w - g_dac_r) < VIZ_DAC_FIFO_N) {
        uint32_t didx = (g_dac_w & (VIZ_DAC_FIFO_N - 1u)) * 2u;
        g_dac_fifo[didx]      = l;
        g_dac_fifo[didx + 1u] = r;
        g_dac_w++;
    }
}

static void silence_audio_dma(void) {
    for (uint32_t i = 0; i < 2u * VIZ_AUDIO_HALF_WORDS; i++) {
        g_alnk_buf[i] = 0;
    }
}

void fm1_alnk0_irq(void) {
    uint8_t p = fm1_audio_pending();
    fm1_audio_ack_aux(p);
    if (p & FM1_AUDIO_HALF) {
        g_in_audio = 1u;
        uac_render_start();
        uint32_t half = fm1_audio_free_half();
        int32_t *dst = g_alnk_buf + half * VIZ_AUDIO_HALF_WORDS;
        if (g_usb_dev_on && uac_play_take(dst, HALF_FRAMES)) {
            /* Servo-locked 44.1 kHz USB Audio OUT -> lock-free FFT capture ring (+ optional DAC) */
            for (uint32_t i = 0; i < HALF_FRAMES; i++) {
                if ((uint32_t)(g_fft_w - g_fft_r) < 1024u) {
                    uint32_t idx = (g_fft_w & 1023u) * 2u;
                    int32_t l = dst[i * 2u] >> 8;
                    int32_t r = dst[i * 2u + 1u] >> 8;
                    if (l > 32767) l = 32767; else if (l < -32768) l = -32768;
                    if (r > 32767) r = 32767; else if (r < -32768) r = -32768;
                    g_fft_pcm_ring[idx]      = (int16_t)l;
                    g_fft_pcm_ring[idx + 1u] = (int16_t)r;
                    g_fft_w++;
                }
            }
            RING_PUBLISH();
            if (!g_audio_thru) {
                for (uint32_t i = 0; i < VIZ_AUDIO_HALF_WORDS; i++) dst[i] = 0;
            }
        } else if (g_usb_host_on) {
            if (!g_audio_thru) {
                /* Muted by default (FM-1 A already plays on its own speaker/headphones):
                 * discard DAC ring cleanly while g_fft_pcm_ring keeps feeding visuals + BBS. */
                g_dac_r = g_dac_w;
                g_host_dac_primed = false;
                for (uint32_t i = 0; i < VIZ_AUDIO_HALF_WORDS; i++) dst[i] = 0;
            } else {
                /* Drift-locked fractional resampler from USB Host UAC1 IN (44.1 / 48 kHz)
                 * to ALNK0 CS4344 I2S DAC (44.1 kHz): primes to 512 frames (2x HALF_FRAMES,
                 * midpoint of the 1024-frame ring) so a 256-frame DMA burst never underruns
                 * or crackles at either 44.1 kHz or 48 kHz. */
                uint32_t fill = (uint32_t)(g_dac_w - g_dac_r);
                if (fill > VIZ_DAC_FIFO_N) {
                    g_dac_r = g_dac_w - 512u;
                    fill = 512u;
                }
                if (!g_host_dac_primed && fill >= 512u) {
                    g_host_dac_primed  = true;
                    g_host_dac_pos_q16 = 0u;
                    uint32_t idx0 = (g_dac_r & (VIZ_DAC_FIFO_N - 1u)) * 2u;
                    g_host_dac_prev_l = g_dac_fifo[idx0];
                    g_host_dac_prev_r = g_dac_fifo[idx0 + 1u];
                    g_dac_r++;
                    fill--;
                }
                if (g_host_dac_primed && fill > 0u) {
                    uint32_t src_rate = vuh.uac_rate ? vuh.uac_rate : 44100u;
                    int32_t base_step = (int32_t)(((src_rate / 100u) << 16) / 441u);
                    int32_t err = (int32_t)fill - 512;
                    int32_t pull = err * 2;
                    if (pull > 512) pull = 512;
                    else if (pull < -512) pull = -512;
                    uint32_t step_q16 = (uint32_t)(base_step + pull);

                    for (uint32_t i = 0; i < VIZ_AUDIO_HALF_WORDS; i += 2u) {
                        while (g_host_dac_pos_q16 >= 65536u && g_dac_r != g_dac_w) {
                            uint32_t idx = (g_dac_r & (VIZ_DAC_FIFO_N - 1u)) * 2u;
                            g_host_dac_prev_l = g_dac_fifo[idx];
                            g_host_dac_prev_r = g_dac_fifo[idx + 1u];
                            g_dac_r++;
                            g_host_dac_pos_q16 -= 65536u;
                        }
                        if (g_dac_r != g_dac_w) {
                            uint32_t idx = (g_dac_r & (VIZ_DAC_FIFO_N - 1u)) * 2u;
                            int32_t cur_l = g_dac_fifo[idx];
                            int32_t cur_r = g_dac_fifo[idx + 1u];
                            int32_t f8 = (int32_t)(g_host_dac_pos_q16 >> 8);
                            dst[i]     = (int32_t)g_host_dac_prev_l * (256 - f8) + cur_l * f8;
                            dst[i + 1] = (int32_t)g_host_dac_prev_r * (256 - f8) + cur_r * f8;
                            g_host_dac_pos_q16 += step_q16;
                        } else {
                            dst[i]     = 0;
                            dst[i + 1] = 0;
                            g_host_dac_primed = false;
                        }
                    }
                } else {
                    for (uint32_t i = 0; i < VIZ_AUDIO_HALF_WORDS; i++) dst[i] = 0;
                }
            }
        } else {
            for (uint32_t i = 0; i < VIZ_AUDIO_HALF_WORDS; i++) {
                dst[i] = 0;
            }
        }
        uac_tap(dst, HALF_FRAMES);
        fm1_audio_ack_half();
        g_in_audio = 0u;
    }
}

/* 3.5 mm TRS MIDI IN: UART1 RX DMA ring (PH8, 31,250 baud) -> cable 1 packets */
#define VIZ_TRS_MIDI_RING_N 128u
static volatile uint8_t g_trs_midi_ring[VIZ_TRS_MIDI_RING_N] __attribute__((aligned(16)));
static viz_midi_uart_parser_t g_trs_midi_parser;
static uint32_t g_trs_midi_rd;
static uint32_t g_trs_midi_pend;

static void vizard_trs_midi_emit(uint32_t pkt, void *ctx) {
    (void)ctx;
    vizard_bsp_midi_rx_pkt(pkt);
}

static void vizard_trs_midi_init(void) {
    viz_midi_uart_init(&g_trs_midi_parser, 1u); /* cable 1 = 3.5 mm TRS MIDI IN */
    g_trs_midi_rd = 0u;
    g_trs_midi_pend = 0u;
    fm1_uart1_midi_init(g_trs_midi_ring, VIZ_TRS_MIDI_RING_N);
}

static void vizard_trs_midi_poll(void) {
    uint32_t n = fm1_uart1_rx_take();
    if (n == 0u) return;
    g_trs_midi_pend += n;
    if (g_trs_midi_pend > VIZ_TRS_MIDI_RING_N) {
        g_trs_midi_parser.drops += g_trs_midi_pend - VIZ_TRS_MIDI_RING_N;
        g_trs_midi_rd = (g_trs_midi_rd + g_trs_midi_pend - VIZ_TRS_MIDI_RING_N) & (VIZ_TRS_MIDI_RING_N - 1u);
        g_trs_midi_pend = VIZ_TRS_MIDI_RING_N;
        viz_midi_uart_reset(&g_trs_midi_parser);
    }
    while (g_trs_midi_pend) {
        uint8_t b = g_trs_midi_ring[g_trs_midi_rd];
        g_trs_midi_rd = (g_trs_midi_rd + 1u) & (VIZ_TRS_MIDI_RING_N - 1u);
        g_trs_midi_pend--;
        viz_midi_uart_feed_byte(&g_trs_midi_parser, b, vizard_trs_midi_emit, NULL);
    }
}

void fm1_timer5_irq(void) {
    static uint32_t sub, last, acc;
    static uint8_t  init, usb_due;
    uint32_t t = fm1_ticks();
    fm1_timer5_ack();
    fm1_input_tick();
    if (!init) {
        init = 1u;
        last = t;
    } else {
        acc += t - last;
        last = t;
        while (acc >= 1000u * FM1_TICKS_PER_US) {
            acc -= 1000u * FM1_TICKS_PER_US;
            fm1_ms++;
        }
    }
    if (++sub == 5u) {
        sub = 0;
        usb_due = 1u;
        if (g_in_audio) {
            if (vizard_usb_host_active()) {
                vuh_uac_poll();
            } else {
                uac_service();
            }
        }
    }
    if (usb_due && !g_in_audio) {
        usb_due = 0u;
        vizard_trs_midi_poll();
        if (vizard_usb_host_active()) {
            vuh_poll();
        } else {
            usb_poll();
        }
    }
}
extern void isr_timer5(void);
extern void isr_alnk0(void);

/* ---- M-UPGRADE OTA hooks (allows reflashing Vizard over USB-MIDI anytime) ---- */
static uint32_t ota_now_ms(void) { return fm1_ms; }
static void ota_idle(void) { fm1_wdt_feed(); }
static int ota_in_area(uint32_t off, uint32_t n) { return FL_IN(off, n, OTA_AREA, OTA_AREA + OTA_AREA_LEN); }
static int ota_erase(uint32_t off) {
    uint32_t took;
    if (!ota_in_area(off, 0x1000u) || (off & 0xFFFu)) return -8;
    silence_audio_dma();
    return fl_erase4k(off, &took);
}
static int ota_prog(uint32_t off, const void *p, uint32_t n) {
    if (!ota_in_area(off, n)) return -8;
    return fl_write(off, p, n);
}
static int ota_fread(uint32_t off, void *p, uint32_t n) { return fl_read(off, p, n); }
static void ota_show(uint32_t step, int32_t code) {
    fm1_lcd_fill_rect(0, 212, 240, 20, 0x0000);
    if (step < 9u) {
        uint32_t w = (step > 6u ? 6u : step) * 40u;
        fm1_lcd_fill_rect(0, 212, w, 20, 0x07FF);
    } else {
        fm1_lcd_fill_rect(0, 212, 240, 20, code == 1 ? 0x07E0 : 0xF800);
    }
}
static void ota_commit(const uint8_t *parm) {
    g_boot_guard.pending = 0;
    g_boot_guard.failed = 0;
    usb_detach();
    fm1_delay_ms(30);
    fm1_enter_update(parm);
}

static void fmt_hex_line(char *out, const char *label, uint32_t v) {
    static const char k_hex[] = "0123456789ABCDEF";
    size_t i = 0;
    while (label[i]) {
        out[i] = label[i];
        i++;
    }
    out[i++] = '0';
    out[i++] = 'X';
    for (int shift = 28; shift >= 0; shift -= 4) {
        out[i++] = k_hex[(v >> (unsigned)shift) & 0xFu];
    }
    out[i] = '\0';
}

static void fm1_fault(const fm1_crash_t *c) {
    if (!g_display_ready) {
        fm1_lcd_init();
        fm1_lcd_backlight(1);
    }
    uint16_t *fb = g_vizard_app.renderer.framebuffer;
    gfx_clear(fb, 0x8000u);
    gfx_fill_rect(fb, 0, 0, 240, 28, 0xF800u);
    gfx_draw_text(fb, 14, 7, "VIZARDFM FAULT", 0xFFFFu, 2);
    if (c) {
        char line[32];
        fmt_hex_line(line, "VEC  ", c->vec);       gfx_draw_text(fb, 12, 42,  line, 0xFFE0u, 2);
        fmt_hex_line(line, "PC   ", c->pc);        gfx_draw_text(fb, 12, 66,  line, 0xFFFFu, 2);
        fmt_hex_line(line, "RETS ", c->rets);      gfx_draw_text(fb, 12, 90,  line, 0xFFFFu, 2);
        fmt_hex_line(line, "DBG  ", c->dbg);       gfx_draw_text(fb, 12, 114, line, 0xFFFFu, 2);
        fmt_hex_line(line, "EMU  ", c->emu);       gfx_draw_text(fb, 12, 138, line, 0xFFFFu, 2);
        fmt_hex_line(line, "SP   ", c->sp);        gfx_draw_text(fb, 12, 162, line, 0xFFFFu, 2);
        fmt_hex_line(line, "UPMS ", c->uptime_ms); gfx_draw_text(fb, 12, 186, line, 0x07FFu, 2);
    }
    gfx_draw_text(fb, 12, 218, "REBOOTING...", 0xFFFFu, 1);
    fm1_lcd_blit(0, 0, 240, 240, fb, 240u * 240u);
    for (uint32_t i = 0; i < 30u; i++) {
        fm1_wdt_feed();
        fm1_delay_ms(100);
    }
    fm1_reboot();
}

/* ================= Vizard HAL Implementation (src/hal/hal.h) ================= */

uint32_t hal_millis(void) { return fm1_ms; }
void hal_sleep_ms(uint32_t ms) { fm1_delay_ms(ms); }

bool hal_usb_vbus_present(void) {
    /* On FM-1, usb.config == 1 only when an external USB Host (PC/phone) has configured us
     * (usb.up is always 1 as soon as usb_start() brings up the local SIE, even unplugged). */
    return usb.config != 0u;
}

static void vizard_update_battery(uint32_t now_ms) {
    if ((now_ms - g_last_batt_ms) < 100u && g_batt_ema_x16 != 0) return;
    g_last_batt_ms = now_ms;
    int32_t b = fm1_adc_read(FM1_ADC_BATT);
    if (b <= 0) return;
    int32_t b16 = b * 16;
    if (g_batt_ema_x16 == 0) {
        g_batt_ema_x16 = b16;
    } else {
        g_batt_ema_x16 += (b16 - g_batt_ema_x16) / 16;
    }
    /* Verified M-VAVE FM-1 battery divider ADC scale (stock / fm1-base):
     * 500 (~3.35V empty) .. 531 (25%) .. 561 (50%) .. 591 (75%) .. 620 (~4.20V full) */
    int32_t raw = (g_batt_ema_x16 + 8) / 16;
    int32_t pct;
    if (raw <= 500)      pct = 0;
    else if (raw >= 620) pct = 100;
    else                 pct = ((raw - 500) * 100) / 120;

    /* +-2% hysteresis prevents digit jitter while charging or under Wi-Fi TX load */
    int32_t diff = pct - (int32_t)g_batt_pct;
    if (g_batt_ema_x16 == b16 || pct == 0 || pct == 100 || diff >= 2 || diff <= -2) {
        g_batt_pct = (uint8_t)pct;
    }
}

uint8_t hal_battery_percent(void) {
    return g_batt_pct;
}

void hal_log(const char *tag, const char *fmt, ...) {
    (void)tag; (void)fmt;
}

bool hal_display_init(void) {
    if (g_display_ready) return true;
    if (fm1_lcd_init() != 0) return false;
    uint32_t f = irq_save();
    fm1_lcd_backlight(1);
    irq_restore(f);
    g_display_ready = true;
    return true;
}

void hal_display_set_brightness(uint8_t level) {
    uint32_t f = irq_save();
    fm1_lcd_backlight(level > 12u ? 1 : 0);
    irq_restore(f);
}

static void vizard_wifi_poll(void);

void hal_display_flush(const uint16_t *fb_rgb565, uint16_t x, uint16_t y, uint16_t w, uint16_t h) {
    if (!fb_rgb565 || !w || !h) return;
    if (x == 0 && y == 0 && w == VIZ_DISP_WIDTH && h == VIZ_DISP_HEIGHT) {
        /* Split 115.2 kB SPI blit into 4x60-row bands (~5.7 ms each) so Wi-Fi RX/TX
         * pacing never pauses for >25 ms during full-screen TFT refresh. */
        const uint16_t band_h = 60u;
        for (uint16_t row = 0; row < VIZ_DISP_HEIGHT; row = (uint16_t)(row + band_h)) {
            fm1_lcd_blit(0, row, VIZ_DISP_WIDTH, band_h,
                         fb_rgb565 + (size_t)row * VIZ_DISP_WIDTH,
                         (uint32_t)VIZ_DISP_WIDTH * band_h);
            vizard_wifi_poll();
        }
    } else {
        /* Sub-rectangle flush row by row */
        for (uint16_t r = 0; r < h; r++) {
            fm1_lcd_blit(x, (uint32_t)y + r, w, 1u, fb_rgb565 + (size_t)(y + r) * VIZ_DISP_WIDTH + x, w);
        }
    }
}

void hal_display_sleep(bool enable) {
    hal_display_set_brightness(enable ? 0u : 220u);
}

/* Verified M-VAVE FM-1 physical matrix IDs (from felucca-bsp / fm1-base PANEL_DEFAULT):
 *   Encoders: 0=SELECT, 1=ALGORITHM, 2=KNOB1, 3=KNOB2, 4=KNOB3, 5=KNOB4, 6=PRESETS
 *   Buttons:  0=OCT-, 1=OCT+, 2=FX, 3=SEL, 4=ENV, 5=LFO, 6=EDIT, 7=GLO, 8=HOME,
 *             9=SAVE, 10=ARP, 11=SEQ, 12=PLAY, 13=REC */
static const uint8_t k_enc_to_phys[FM1_NUM_ENCODERS] = {
    [ENC_PRESETS]   = 6u,
    [ENC_ALGORITHM] = 1u,
    [ENC_SELECT]    = 0u,
    [ENC_KNOB1]     = 2u,
    [ENC_KNOB2]     = 3u,
    [ENC_KNOB3]     = 4u,
    [ENC_KNOB4]     = 5u,
};

static const uint8_t k_btn_to_phys[FM1_NUM_BUTTONS] = {
    [BTN_FX]        =  2u,
    [BTN_ENV]       =  4u,
    [BTN_LFO]       =  5u,
    [BTN_ARP]       = 10u,
    [BTN_SEQ]       = 11u,
    [BTN_PLAY]      = 12u,
    [BTN_REC]       = 13u,
    [BTN_EDIT]      =  6u,
    [BTN_SAVE]      =  9u,
    [BTN_HOME]      =  8u,
    [BTN_GLO]       =  7u,
    [BTN_OCT_MINUS] =  0u,
    [BTN_OCT_PLUS]  =  1u,
    [BTN_TEMPO_AUX] =  3u, /* Physical SEL button */
};

bool hal_input_init(void) {
    if (g_input_ready) return true;
    fm1_input_init();
    fm1_adc_init();
    g_input_ready = true;
    return true;
}

void hal_input_poll(hal_input_state_t *out) {
    if (!out) return;
    for (uint32_t e = 0; e < FM1_NUM_ENCODERS; e++) {
        int32_t s = fm1_enc_take(k_enc_to_phys[e]);
        if (s > 127) s = 127;
        if (s < -127) s = -127;
        out->encoder_delta[e] = (int8_t)s;
    }
    if ((fm1_ms - g_last_adc_ms) >= 32u) {
        g_last_adc_ms = fm1_ms;
        int32_t m = fm1_adc_read(FM1_ADC_MASTER);
        if (m >= 0) g_cached_pot = m;
    }
    vizard_update_battery(fm1_ms);
    out->master_pot = (uint8_t)(g_cached_pot >> 2); /* 10-bit -> 0..255 */
    uint32_t raw_btns = fm1_in.buttons;
    uint16_t mapped = 0u;
    for (uint32_t b = 0; b < FM1_NUM_BUTTONS; b++) {
        if (raw_btns & (1u << k_btn_to_phys[b])) {
            mapped |= (uint16_t)(1u << b);
        }
    }
    out->buttons_state = mapped;
    out->keys_state    = fm1_in.notes & 0x07FFFFFFu;
}

static void set_led_id(uint32_t id, int lit, int dim) {
    for (uint32_t p = 0; p < FM1_NCOL; p++) {
        for (uint32_t r = 1; r < 5u; r++) {
            if (FM1_KEYMAP[r][p] == (int8_t)id) {
                uint8_t bit = (uint8_t)(1u << r);
                if (lit) {
                    fm1_led[p] |= bit;
                    fm1_led_dim[p] &= (uint8_t)~bit;
                } else if (dim) {
                    fm1_led[p] &= (uint8_t)~bit;
                    fm1_led_dim[p] |= bit;
                } else {
                    fm1_led[p] &= (uint8_t)~bit;
                    fm1_led_dim[p] &= (uint8_t)~bit;
                }
            }
        }
    }
}

void hal_led_set_button(fm1_button_id_t btn, fm1_led_color_t color) {
    if ((unsigned)btn >= FM1_NUM_BUTTONS) return;
    uint32_t phys = k_btn_to_phys[btn];
    if (btn == BTN_PLAY) {
        /* PLAY has a red LED on matrix id 12 and a green LED at col 8, row PA5 (bit 1) */
        int red = (color == LED_RED || color == LED_AMBER || color == LED_ON);
        int grn = (color == LED_GREEN || color == LED_AMBER);
        set_led_id(phys, red, color == LED_DIM);
        if (grn) fm1_led[8] |= (1u << 1);
        else     fm1_led[8] &= (uint8_t)~(1u << 1);
        return;
    }
    set_led_id(phys, color != LED_OFF && color != LED_DIM, color == LED_DIM);
}

void hal_led_set_key(uint8_t key_idx, uint8_t brightness) {
    if (key_idx >= FM1_NUM_KEYS) return;
    set_led_id(14u + (uint32_t)key_idx, brightness >= 128u, brightness > 0u && brightness < 128u);
}

void hal_led_commit(void) {}

/* SPI NOR Flash partitions inside safe plain window (FL_DATA_LO = 0x097000) */
static uint32_t flash_part_addr(hal_flash_part_t part) {
    return (part == HAL_FLASH_PART_CONFIG) ? FL_DATA_LO : (FL_DATA_LO + 0x1000u);
}

bool hal_flash_read(hal_flash_part_t part, uint32_t offset, void *buf, size_t len) {
    if (!g_flash_ok || !buf || offset + len > 0x1000u) return false;
    return fl_read(flash_part_addr(part) + offset, buf, (uint32_t)len) == 0;
}

bool hal_flash_write(hal_flash_part_t part, uint32_t offset, const void *buf, size_t len) {
    if (!g_flash_ok || !buf || offset + len > 0x1000u) return false;
    fm1_wdt_feed();
    int rc = fl_write(flash_part_addr(part) + offset, buf, (uint32_t)len);
    fm1_wdt_feed();
    return rc == 0;
}

bool hal_flash_erase(hal_flash_part_t part) {
    if (!g_flash_ok) return false;
    uint32_t took = 0;
    silence_audio_dma();
    fm1_wdt_feed();
    int rc = fl_erase4k(flash_part_addr(part), &took);
    fm1_wdt_feed();
    return rc == 0;
}

/* USB Device via felucca-bsp chip/usb.c + USB Audio/MIDI Host via vizard_usb_host.h */
bool hal_usb_device_start(const char *product_string, hal_usb_midi_rx_cb_t midi_cb, void *ctx) {
    (void)product_string;
    g_dev_midi_cb = midi_cb;
    g_dev_ctx = ctx;
    g_usb_host_on = false;
    g_usb_dev_on = true;
    vizard_usb_host_switch(0);
    return true;
}

void hal_usb_device_stop(void) {
    g_usb_dev_on = false;
    g_dev_midi_cb = NULL;
    g_dev_ctx = NULL;
}

/* Pack raw MIDI bytes (3-byte CC/Note or SysEx) into 4-byte USB-MIDI Event Packets.
 * SysEx uses felucca-bsp's dedicated sx_out_q atomically (all-or-nothing) so a frame
 * is NEVER cut mid-SysEx without F7 (which would hang OS/browser WebMIDI parsers). */
bool hal_usb_device_midi_send(const uint8_t *midi_bytes, size_t len) {
    if (!g_usb_dev_on || !midi_bytes || len == 0 || !usb_midi_out_ready()) return false;
    if (midi_bytes[0] == 0xF0u) {
        if (!usb.config || usb.suspended || sx_busy) return false;
        uint32_t need = (uint32_t)((len + 2u) / 3u);
        if ((uint32_t)(SXQ - (so_w - so_r)) < need) return false;
        sx_busy = 1u;
        size_t i = 0;
        while (i < len) {
            size_t rem = len - i;
            uint8_t b0 = midi_bytes[i];
            uint8_t b1 = (rem > 1u) ? midi_bytes[i + 1u] : 0u;
            uint8_t b2 = (rem > 2u) ? midi_bytes[i + 2u] : 0u;
            uint8_t cin;
            if (rem > 3u)      { cin = 0x04u; i += 3u; }
            else if (rem == 3u){ cin = 0x07u; i += 3u; }
            else if (rem == 2u){ cin = 0x06u; i += 2u; }
            else               { cin = 0x05u; i += 1u; }
            sx_out_q[so_w % SXQ] = (uint32_t)cin | ((uint32_t)b0 << 8) |
                                   ((uint32_t)b1 << 16) | ((uint32_t)b2 << 24);
            RING_PUBLISH();
            so_w++;
        }
        sx_busy = 0u;
        return true;
    }
    if (len >= 3u) {
        uint8_t cin = (uint8_t)(midi_bytes[0] >> 4);
        uint32_t pkt = (uint32_t)cin | ((uint32_t)midi_bytes[0] << 8) |
                       ((uint32_t)midi_bytes[1] << 16) | ((uint32_t)midi_bytes[2] << 24);
        return midi_out_try(pkt) != 0;
    }
    return false;
}

bool hal_usb_device_is_connected(void) {
    return g_usb_dev_on && usb.config != 0u;
}

bool hal_usb_ncm_is_ready(void) {
    return g_usb_dev_on && usb_ncm_ready() != 0;
}

bool hal_usb_host_start(hal_usb_audio_rx_cb_t audio_cb, hal_usb_midi_rx_cb_t midi_cb, void *ctx) {
    g_host_audio_cb    = audio_cb;
    g_host_midi_cb     = midi_cb;
    g_host_ctx         = ctx;
    g_usb_dev_on       = false;
    g_usb_host_on      = true;
    g_dac_r            = g_dac_w;
    g_fft_r            = g_fft_w;
    g_host_dac_primed  = false;
    g_host_dac_pos_q16 = 0u;
    vizard_usb_host_switch(1);
    return true;
}

void hal_usb_host_stop(void) {
    vizard_usb_host_switch(0);
    g_usb_host_on     = false;
    g_host_dac_primed = false;
    g_host_audio_cb   = NULL;
    g_host_midi_cb    = NULL;
    g_host_ctx        = NULL;
}

bool hal_usb_host_is_attached(void) {
    return g_usb_host_on && vizard_usb_host_connected() != 0u;
}

bool hal_usb_host_pc_detected(void) {
    return vizard_usb_host_take_pc_detected() != 0u;
}

void hal_usb_host_get_diag(char *buf, size_t buf_len) {
    vizard_usb_host_get_diag(buf, buf_len);
}

/* ALNK0 CS4344 I2S DAC pass-through */
bool hal_audio_dac_init(uint32_t sample_rate) {
    (void)sample_rate;
    if (g_dac_running) return true;
    /* fm1_audio_init_checked() attaches FM1_IRQ_ALNK0 into FM1_VEC (0x01C7FE00)
     * and requires global interrupts disabled + top-of-RAM vector table unlocked. */
    uint32_t f = irq_save();
    bool was_locked = g_top_locked;
    if (was_locked) fm1_guard_unlock_top();
    int rc = fm1_audio_init_checked(g_alnk_buf, sizeof(g_alnk_buf) / sizeof(g_alnk_buf[0]),
                                    VIZ_AUDIO_HALF_WORDS, FM1_AUDIO_RATE, isr_alnk0, 3);
    if (was_locked) fm1_guard_lock_top();
    irq_restore(f);
    g_dac_running = (rc == FM1_AUDIO_OK);
    return g_dac_running;
}

void hal_audio_dac_write(const int16_t *pcm_stereo, size_t num_frames) {
    if (!g_dac_running || !pcm_stereo) return;
    for (size_t i = 0; i < num_frames; i++) {
        if ((uint32_t)(g_dac_w - g_dac_r) < VIZ_DAC_FIFO_N) {
            uint32_t idx = (g_dac_w & (VIZ_DAC_FIFO_N - 1u)) * 2u;
            g_dac_fifo[idx]      = pcm_stereo[i * 2u];
            g_dac_fifo[idx + 1u] = pcm_stereo[i * 2u + 1u];
            g_dac_w++;
        }
    }
}

void hal_audio_dac_deinit(void) {
    /* Keep ALNK0 DMA running (outputting silence) so headphone pass-through stays
     * click-free across mode switches and emulators (Mutafono/fm1-emu) remain
     * paced to 1.0x real-time via the 48 kHz I2S audio clock. */
    g_dac_r = g_dac_w;
}

void hal_audio_set_thru(bool enable) {
    g_audio_thru = enable;
    if (!enable) {
        g_host_dac_primed = false;
    }
}

bool hal_audio_get_thru(void) {
    return g_audio_thru;
}

/* Bare-metal USB CDC-NCM wired Ethernet bridge (http://192.168.7.1 over USB-C) */
static usb_ncm_net_t g_usb_ncm_net;

static bool vizard_ncm_eth_tx(void *ctx, const uint8_t *eth, uint32_t len) {
    (void)ctx;
    if (!usb_ncm_ready() || len > FELUCCA_NCM_TX_MAX) return false;
    uint32_t t0 = fm1_ms;
    uint8_t *dst = usb_ncm_tx_frame();
    while (!dst && (uint32_t)(fm1_ms - t0) < 5u) {
        fm1_wdt_feed();
        dst = usb_ncm_tx_frame();
    }
    if (!dst) return false;
    memcpy(dst, eth, len);
    return usb_ncm_tx_send(len) != 0;
}

static void vizard_ncm_on_datagram(void *ctx, const uint8_t *eth, uint32_t len) {
    (void)ctx;
    usb_ncm_net_rx_eth(&g_usb_ncm_net, eth, len, fm1_ms);
}

static void vizard_usb_ncm_poll(void) {
    if (!g_usb_ncm_net.running || !usb_ncm_ready()) return;
    for (uint32_t i = 0; i < 4u; i++) {
        const uint8_t *ntb = NULL;
        uint32_t n = usb_ncm_rx(&ntb);
        if (!n) break;
        (void)ncm_ntb_each(ntb, n, vizard_ncm_on_datagram, NULL);
        usb_ncm_rx_done();
    }
    usb_ncm_net_poll(&g_usb_ncm_net, fm1_ms);
}

/* Bare-metal FM-1 BLE-MIDI peripheral (shares 2.4 GHz RF with Wi-Fi via rf_share.h) */
#include "vizard_ble_fm1.h"

/* Bare-metal FM-1 Wi-Fi (SoftAP + STA + DHCP + Captive DNS/mDNS + mini_tcp HTTP/WS) */
#include "vizard_wifi_fm1.h"

/* ================= Vizard HAL BLE-MIDI Power & Status Hooks ================= */

void hal_ble_set_enabled(bool enable) {
    if (enable) {
        vw_init_mac();
        vizard_ble_ensure_radio(g_vw.mac, true);
    } else {
        vizard_ble_stop();
    }
}

bool hal_ble_is_enabled(void) {
    return g_ble_enabled;
}

bool hal_ble_is_connected(void) {
    return g_ble_enabled && g_ble_ready != 0u;
}

void hal_ble_set_fast_adv(bool fast) {
    vizard_ble_set_fast_adv(fast);
}

void hal_ble_get_name(char *buf, size_t buf_len) {
    if (!buf || !buf_len) return;
    snprintf(buf, buf_len, "%s", g_ble_name_cache);
}

bool hal_ble_midi_send(const uint8_t *midi_bytes, size_t len) {
    return vizard_ble_midi_send(midi_bytes, len);
}

/* Answer M-UPGRADE identity handshakes with the full FELUCCA_ID ("FM-1_5891")
 * even on the plain 7-byte HS_QUERY so The Firmware Hub's exact whoIs() matcher
 * recognizes VizardFM directly instead of seeing a 3-digit truncated "FM-1_589". */
static uint32_t vizard_ota_service(void) {
    uint32_t d = ota_take();
    if (ota_hs(d)) {
        ota_reply_identity(1);
    }
    return d;
}

/* Drain USB-MIDI CIN packets from ISR ring, keep usb.c RX queues drained so EP1 OUT
 * never NAK-stalls the host, and feed captured UAC OUT PCM into local fixed-point FFT. */
static void drain_usb_inputs(fm1_viz_app_t *app) {
    /* 0. Keep felucca-bsp's built-in MIDI & OTA SysEx rings drained so ep1_take() never NAK-stalls! */
    mi_r = mi_w;
    midi_in_overflow = 0u;
    while (vizard_ota_service()) {
        fm1_wdt_feed();
    }

    /* 1. Drain USB/TRS/BLE MIDI CIN packets -> decode payload length (1..3 bytes) */
    while (g_midi_rx_r != g_midi_rx_w) {
        uint32_t pkt = g_midi_rx_ring[g_midi_rx_r & (VIZ_MIDI_RX_RING_N - 1u)];
        g_midi_rx_r++;
        uint8_t cable = (uint8_t)((pkt >> 4) & 0x0Fu);
        uint8_t cin   = (uint8_t)(pkt & 0x0Fu);
        uint8_t bytes[3] = { (uint8_t)(pkt >> 8), (uint8_t)(pkt >> 16), (uint8_t)(pkt >> 24) };
        size_t n = 0;
        if (cin == 0x4u || cin == 0x7u || cin == 0x8u || cin == 0x9u ||
            cin == 0xAu || cin == 0xBu || cin == 0xEu) n = 3u;
        else if (cin == 0x2u || cin == 0x6u || cin == 0xCu || cin == 0xDu) n = 2u;
        else if (cin == 0x5u || cin == 0xFu) n = 1u;

        if (n > 0) {
            if (cable == 1u || cable == 2u) {
                /* Cable 1 = 3.5 mm TRS MIDI IN, Cable 2 = BLE MIDI -> always drive visuals */
                fm1_viz_app_on_ext_midi(app, bytes, n, fm1_ms);
            } else {
                /* Cable 0 = USB Device (BBS SysEx + musical MIDI) or USB Host */
                if (g_usb_dev_on && g_dev_midi_cb) g_dev_midi_cb(bytes, n, g_dev_ctx);
                else if (g_usb_host_on && g_host_midi_cb) g_host_midi_cb(bytes, n, g_host_ctx);
                /* Also route non-SysEx musical MIDI (Clock, Note On, CC, PC) from USB Device */
                if (g_usb_dev_on && cin != 0x4u && cin != 0x5u && cin != 0x6u && cin != 0x7u) {
                    fm1_viz_app_on_ext_midi(app, bytes, n, fm1_ms);
                }
            }
        }
    }

    /* 1b. Drain BLE-MIDI peripheral packets (cable 2 -> unified external MIDI) */
    drain_ble_midi(app);

    /* 2. Drain USB Audio OUT samples captured by fm1_alnk0_irq() into local fixed-point FFT */
    static int16_t fft_chunk[64u * 2u];
    while ((uint32_t)(g_fft_w - g_fft_r) >= 64u) {
        for (uint32_t i = 0; i < 64u; i++) {
            uint32_t idx = (g_fft_r & 1023u) * 2u;
            fft_chunk[i * 2u]      = g_fft_pcm_ring[idx];
            fft_chunk[i * 2u + 1u] = g_fft_pcm_ring[idx + 1u];
            g_fft_r++;
        }
        audio_fft_process_pcm(&app->dsp, fft_chunk, 64u, app->config.globals.fft_smoothing);
    }
}

static int vizard_cpu1_worker_run(viz_worker_fn_t fn, uint32_t arg) {
    return fm1_cpu1_run(fn, arg);
}

static int vizard_cpu1_worker_wait(void) {
    return fm1_cpu1_wait();
}

static void vizard_baremetal_main(void) {
    /* Raise core/SRAM rails & enable tuned DC-DC (same as M-VAVE V15 & fm1-base) */
    fm1_vdc14_raise(7u);
    fm1_sysvdd_raise(15u);
    fm1_power_stock();
    fm1_clock_stock(); /* Normalize to full 360 MHz (even when booted via m-bootloader at 320 MHz) */

    /* Start CPU1 worker before timers, audio, or top-of-RAM lock (IRQs off, auto-fallback on unstable silicon) */
    fm1_cpu1_bar_build(0x56495A31u);
    (void)fm1_cpu1_start();

    g_flash_jedec = fl_jedec();
    g_flash_ok = (g_flash_jedec == 0x856014u || g_flash_jedec == 0xB36014u);
    if (g_flash_ok) {
        fl_plain_window_init();
        ota_boot_cleanup();
    }

    /* Initialize display, input, USB, ALNK0 audio DMA, and TIMER5 while IRQs are
     * disabled and the top-of-RAM vector table (0x01C7FD50..0x01C7FFFF) is unlocked. */
    fm1_lcd_init();
    fm1_lcd_fill_rect(0, 0, 240, 240, 0x0882u); /* Splash dark slate before backlight on */
    fm1_lcd_backlight(1);
    g_display_ready = true;

    fm1_input_init();
    fm1_adc_init();
    vizard_trs_midi_init(); /* UART1 RX DMA on PH8 before TIMER5 starts (PORTH RMW) */
    g_input_ready = true;

    {
        static const uint8_t k_ncm_host_mac[6] = { 0x02u, 0x56u, 0x49u, 0x5Au, 0x46u, 0x4Eu };
        usb_ncm_set_mac(k_ncm_host_mac);
    }
    usb_start();

    /* Attach ALNK0 I2S DMA ISR BEFORE locking top of RAM & enabling IRQs.
     * Enables click-free headphone pass-through and locks fm1-emu/Mutafono to 1.0x real-time. */
    hal_audio_dac_init(FM1_AUDIO_RATE);

    fm1_timer5_start(isr_timer5, 4);
    fm1_guard_lock_top();
    g_top_locked = true;
    fm1_irq_enable_all();

    /* Allow USB host / emulator enumeration (up to 600 ms) before boot-time
     * VBUS/mode detection so PC / Mutafono sessions start in USB Device mode
     * instead of falling into Mode 1 (USB Host Standalone). */
    {
        uint32_t usb_wait_start = fm1_ms;
        while ((fm1_ms - usb_wait_start) < 600u) {
            fm1_wdt_feed();
            usb_retry(fm1_ms);
            while (vizard_ota_service()) {}
            if (usb.config != 0u) break;
            fm1_delay_ms(5);
        }
    }

    fm1_viz_app_init(&g_vizard_app, FM1_VIZ_HTTP_PORT, true);
    if (fm1_cpu1_on) {
        viz_renderer_set_worker(&g_vizard_app.renderer, vizard_cpu1_worker_run, vizard_cpu1_worker_wait);
    }

    uint32_t last_frame_ms = fm1_ms;
    for (;;) {
        uint32_t now = fm1_ms;
        fm1_wdt_feed();
        vizard_usb_host_task(now);
        if (!vizard_usb_host_active() && !vizard_usb_host_drp_probing()) {
            usb_retry(now);
        }

        /* Soft-key SysEx to enter UBOOT rescue or M-UPGRADE OTA over USB-MIDI */
        if (usb.uboot_req) {
            vizard_ble_stop();
            fm1_cpu1_stop();
            vizard_usb_host_detach();
            usb_detach();
            fm1_delay_ms(30);
            fm1_enter_uboot();
        }
        drain_usb_inputs(&g_vizard_app);
        vizard_usb_ncm_poll();
        vizard_wifi_poll();
        if (usb.ota_req) {
            usb.ota_req = 0;
            vizard_ble_stop();
            if (g_flash_ok) ota_session();
        }

        if (!g_boots_ok && now > 2000u) {
            g_boots_ok = 1;
            g_boot_guard.pending = 0;
            g_boot_guard.failed = 0;
        }

        now = fm1_ms;
        /* While actively streaming the 94 kB BBS HTML over SoftAP Wi-Fi (~1-2s),
         * throttle TFT redraw to ~4 FPS so >90% of CPU services Wi-Fi RX/TX pacing. */
        uint32_t frame_period = vizard_wifi_http_busy() ? 250u :
                                (g_vw.state == HAL_WIFI_STA_CONNECTING) ? 66u : VIZ_FRAME_PERIOD_MS;
        if ((now - last_frame_ms) >= frame_period) {
            last_frame_ms = now;
            fm1_viz_app_step(&g_vizard_app, now);
            drain_usb_inputs(&g_vizard_app);
            vizard_usb_ncm_poll();
            vizard_wifi_poll();
        }
    }
}

void fm1_cstart(void) {
    uint32_t *s, *d;
    fm1_time_init();
    fm1_wdt_arm(0x0D);

    /* 2-failed-boot recovery guard -> drops safely into UBOOT */
    if (g_boot_guard.magic != 0x56495A31u || g_boot_guard.pending > 1u || g_boot_guard.failed > 1u) {
        g_boot_guard.magic = 0x56495A31u;
        g_boot_guard.failed = 0;
        g_boot_guard.pending = 0;
    }
    if (g_boot_guard.pending) g_boot_guard.failed++;
    g_boot_guard.pending = 1;
    if (g_boot_guard.failed >= 2u) {
        g_boot_guard.failed = 0;
        g_boot_guard.pending = 0;
        fm1_enter_uboot();
    }

    fm1_irq_init();
    for (d = _bss_start; d < _bss_end; d++) *d = 0;
    for (s = _data_load, d = _data_start; d < _data_end; s++, d++) *d = *s;
    for (s = _rt_load, d = _rt_start; d < _rt_end; s++, d++) *d = *s;

    fm1_guard_enable(FM1_GUARD_STACK | FM1_GUARD_WRITE | FM1_GUARD_BUS | FM1_GUARD_PC);
    vizard_baremetal_main();
    for (;;) ;
}
