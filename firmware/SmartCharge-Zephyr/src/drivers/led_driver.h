#ifndef LED_DRIVER_H
#define LED_DRIVER_H

#include <zephyr/drivers/pwm.h>

typedef struct {
	const struct pwm_dt_spec spec;
	int brightness;   /* 0 - 255 */
	int fade_amount;  /* +5 或 -5 */
} LedDriver;

void led_init(LedDriver *l);
void led_breathe(LedDriver *l);
void led_on(LedDriver *l);
void led_off(LedDriver *l);

#endif /* LED_DRIVER_H */
