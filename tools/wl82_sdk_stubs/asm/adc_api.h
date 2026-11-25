#ifndef WL82_STUB_ASM_ADC_H
#define WL82_STUB_ASM_ADC_H

#include <stdint.h>

#define AD_CH_PA08 8u
#define AD_CH_VBAT 15u

void     adc_add_sample_ch(uint32_t ch);
uint32_t adc_get_value(uint32_t ch);
uint32_t adc_get_voltage(uint32_t ch);

#endif
