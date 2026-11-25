#ifndef FM1_ST7789_H
#define FM1_ST7789_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/* ST7789V SPI TFT Command Definitions (240x240 RGB565) */
#define ST7789_CMD_SWRESET  0x01u
#define ST7789_CMD_SLPIN    0x10u
#define ST7789_CMD_SLPOUT   0x11u
#define ST7789_CMD_INVON    0x21u
#define ST7789_CMD_DISPOFF  0x28u
#define ST7789_CMD_DISPON   0x29u
#define ST7789_CMD_CASET    0x2Au
#define ST7789_CMD_RASET    0x2Bu
#define ST7789_CMD_RAMWR    0x2Cu
#define ST7789_CMD_MADCTL   0x36u
#define ST7789_CMD_COLMOD   0x3Au

typedef struct {
    void (*spi_write_cmd)(uint8_t cmd);
    void (*spi_write_data)(const uint8_t *data, size_t len);
    void (*spi_write_dma)(const uint16_t *pixels_be, size_t count);
    void (*set_reset)(bool active);
    void (*set_backlight)(uint8_t duty);
    void (*delay_ms)(uint32_t ms);
} st7789_bus_t;

bool st7789_init(const st7789_bus_t *bus);
void st7789_set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1);
void st7789_flush_rgb565(const uint16_t *fb_rgb565, uint16_t x, uint16_t y, uint16_t w, uint16_t h);
void st7789_set_brightness(uint8_t level);
void st7789_sleep(bool enable);

#endif /* FM1_ST7789_H */
