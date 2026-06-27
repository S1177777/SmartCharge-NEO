#include "button_driver.h"
#include "config.h"
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(button_driver, LOG_LEVEL_INF);

static void button_isr(const struct device *dev, struct gpio_callback *cb,
		       uint32_t pins)
{
	ButtonDriver *b = CONTAINER_OF(cb, ButtonDriver, cb_data);
	b->last_isr_time = k_uptime_get();
	b->pending = true;
}

void button_init(ButtonDriver *b)
{
	if (!gpio_is_ready_dt(&b->spec)) {
		LOG_ERR("Button GPIO not ready");
		return;
	}
	gpio_pin_configure_dt(&b->spec, GPIO_INPUT | GPIO_PULL_UP);
	gpio_pin_interrupt_configure_dt(&b->spec, GPIO_INT_EDGE_FALLING);

	gpio_init_callback(&b->cb_data, button_isr, BIT(b->spec.pin));
	gpio_add_callback(b->spec.port, &b->cb_data);

	b->last_isr_time = 0;
	b->pending = false;
	b->pressed = false;
	LOG_INF("Button init OK (pin %d)", b->spec.pin);
}

void button_update(ButtonDriver *b)
{
	if (!b->pending) {
		return;
	}
	/* 去抖：ISR 触发后超过 DEBOUNCE_DELAY_MS 才确认 */
	if ((k_uptime_get() - b->last_isr_time) >= DEBOUNCE_DELAY_MS) {
		b->pending = false;
		b->pressed = true;
	}
}

bool button_was_pressed(ButtonDriver *b)
{
	if (b->pressed) {
		b->pressed = false;
		return true;
	}
	return false;
}
