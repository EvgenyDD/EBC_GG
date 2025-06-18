#ifndef ADC_H__
#define ADC_H__

#include <stdbool.h>
#include <stdint.h>

typedef struct
{
	int16_t t_mcu; // 0.1C
} adc_val_t;

void adc_init(void);
void adc_trig_conv(void);
bool adc_track(void);

extern adc_val_t adc_val;

#endif // ADC_H__