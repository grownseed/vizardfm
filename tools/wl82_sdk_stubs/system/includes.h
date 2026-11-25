#ifndef WL82_STUB_SYSTEM_INCLUDES_H
#define WL82_STUB_SYSTEM_INCLUDES_H

#include <stdint.h>
#include <stddef.h>

typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;

uint32_t timer_get_ms(void);
void     os_time_dly(uint32_t ticks);

#endif
