#include "led_driver.h"
#include "config.h"
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(led_driver, LOG_LEVEL_INF);

void led_init(LedDriver *l)
{
	if (!pwm_is_ready_dt(&l->spec)) {
		LOG_ERR("PWM LED not ready");
		return;
	}
	l->brightness = 0;
	l->fade_amount = LED_BREATHE_STEP;
	/* 初始关闭 */
	pwm_set_dt(&l->spec, LED_PWM_PERIOD_NS, 0);
	LOG_INF("LED init OK");
}

void led_breathe(LedDriver *l)
{
	/* brightness 0-255 映射到 PWM pulse 0-period */
	uint32_t pulse = (uint32_t)((l->brightness * (uint64_t)LED_PWM_PERIOD_NS) / 255);
	pwm_set_dt(&l->spec, LED_PWM_PERIOD_NS, pulse);

	l->brightness += l->fade_amount;
	if (l->brightness <= 0 || l->brightness >= 255) {
		l->fade_amount = -l->fade_amount;
	}
	/* 限制范围 */
	if (l->brightness < 0)   { l->brightness = 0; }
	if (l->brightness > 255) { l->brightness = 255; }
}

void led_on(LedDriver *l)
{
	l->brightness = 255;
	pwm_set_dt(&l->spec, LED_PWM_PERIOD_NS, LED_PWM_PERIOD_NS);
}

void led_off(LedDriver *l)
{
	l->brightness = 0;
	pwm_set_dt(&l->spec, LED_PWM_PERIOD_NS, 0);
}
