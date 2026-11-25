#ifndef WL82_STUB_ASM_GPIO_H
#define WL82_STUB_ASM_GPIO_H

#include <stdint.h>

#define IO_PORTA_05 5u
#define IO_PORTA_06 6u
#define IO_PORTA_07 7u
#define IO_PORTB_00 16u

int gpio_set_direction(uint32_t gpio, uint32_t value);
int gpio_read(uint32_t gpio);
int gpio_write(uint32_t gpio, uint32_t value);

#endif
