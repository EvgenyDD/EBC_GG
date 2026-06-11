
#include "led_drv.h"
#include <math.h>

static uint16_t test_progress_counter = 0;

void led_startup_restart(void) { test_progress_counter = 0; }

int led_startup_sample(void)
{
	const int32_t cnt_light_half_width = 100; // ms.
	const int32_t step = 60;

	static uint32_t time_ms_prev = 0;

	if(test_progress_counter > 600) return 1;

	uint32_t time_ms_now = system_time_ms;

	if(time_ms_now != time_ms_prev)
	{
		test_progress_counter++;
		time_ms_prev = time_ms_now;
	}

	for(int32_t i = 0; i < LED_COUNT; i++)
	{
		led_drv_set_led_manual((uint32_t)i, interval_hit(test_progress_counter, step * (1 + i), cnt_light_half_width, 100000));
	}
	return 0;
}