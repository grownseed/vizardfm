#include "st7789.h"
#include "../core/config.h"

static st7789_bus_t g_bus;
static bool         g_inited = false;
/* Line buffer for RGB565 byte-swap (SPI expects big-endian RGB565) without duplicating full 115KB FB */
static uint16_t     g_line_swap[VIZ_DISP_WIDTH];

static void write_cmd(uint8_t cmd) {
    if (g_bus.spi_write_cmd) g_bus.spi_write_cmd(cmd);
}

static void write_data(const uint8_t *data, size_t len) {
    if (g_bus.spi_write_data) g_bus.spi_write_data(data, len);
}

bool st7789_init(const st7789_bus_t *bus) {
    if (!bus) return false;
    g_bus = *bus;

    if (g_bus.set_reset) {
        g_bus.set_reset(true);
        if (g_bus.delay_ms) g_bus.delay_ms(20);
        g_bus.set_reset(false);
        if (g_bus.delay_ms) g_bus.delay_ms(120);
    }

    write_cmd(ST7789_CMD_SWRESET);
    if (g_bus.delay_ms) g_bus.delay_ms(120);

    write_cmd(ST7789_CMD_SLPOUT);
    if (g_bus.delay_ms) g_bus.delay_ms(20);

    /* 16-bit RGB565 pixel format */
    uint8_t colmod = 0x55u;
    write_cmd(ST7789_CMD_COLMOD);
    write_data(&colmod, 1);

    /* Orientation: RGB, top-to-bottom, left-to-right */
    uint8_t madctl = 0x00u;
    write_cmd(ST7789_CMD_MADCTL);
    write_data(&madctl, 1);

    write_cmd(ST7789_CMD_INVON);
    write_cmd(ST7789_CMD_DISPON);
    if (g_bus.delay_ms) g_bus.delay_ms(10);

    if (g_bus.set_backlight) g_bus.set_backlight(220u);
    g_inited = true;
    return true;
}

void st7789_set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
    uint8_t ca[4] = { (uint8_t)(x0 >> 8), (uint8_t)(x0 & 0xFFu),
                      (uint8_t)(x1 >> 8), (uint8_t)(x1 & 0xFFu) };
    uint8_t ra[4] = { (uint8_t)(y0 >> 8), (uint8_t)(y0 & 0xFFu),
                      (uint8_t)(y1 >> 8), (uint8_t)(y1 & 0xFFu) };
    write_cmd(ST7789_CMD_CASET);
    write_data(ca, 4);
    write_cmd(ST7789_CMD_RASET);
    write_data(ra, 4);
    write_cmd(ST7789_CMD_RAMWR);
}

void st7789_flush_rgb565(const uint16_t *fb_rgb565, uint16_t x, uint16_t y, uint16_t w, uint16_t h) {
    if (!g_inited || !fb_rgb565 || w == 0 || h == 0) return;
    if (x + w > VIZ_DISP_WIDTH || y + h > VIZ_DISP_HEIGHT) return;

    st7789_set_window(x, y, (uint16_t)(x + w - 1u), (uint16_t)(y + h - 1u));
    for (uint16_t row = 0; row < h; row++) {
        const uint16_t *src = fb_rgb565 + (size_t)(y + row) * VIZ_DISP_WIDTH + x;
        for (uint16_t col = 0; col < w; col++) {
            uint16_t p = src[col];
            g_line_swap[col] = (uint16_t)((p >> 8) | (p << 8));
        }
        if (g_bus.spi_write_dma) {
            g_bus.spi_write_dma(g_line_swap, w);
        } else if (g_bus.spi_write_data) {
            g_bus.spi_write_data((const uint8_t *)g_line_swap, (size_t)w * 2u);
        }
    }
}

void st7789_set_brightness(uint8_t level) {
    if (g_bus.set_backlight) g_bus.set_backlight(level);
}

void st7789_sleep(bool enable) {
    if (!g_inited) return;
    write_cmd(enable ? ST7789_CMD_SLPIN : ST7789_CMD_SLPOUT);
    if (g_bus.set_backlight) g_bus.set_backlight(enable ? 0u : 220u);
}
