#ifndef BUTTON_DRIVER_H
#define BUTTON_DRIVER_H

#include <zephyr/drivers/gpio.h>
#include <stdbool.h>
#include <stdint.h>

typedef struct {
	const struct gpio_dt_spec spec;
	struct gpio_callback cb_data;
	volatile int64_t last_isr_time;  /* 记录 ISR 触发时间 (ms) */
	volatile bool pending;           /* ISR 设置，update() 消费 */
	bool pressed;                    /* wasPressed() 消费后清零 */
} ButtonDriver;

void button_init(ButtonDriver *b);
void button_update(ButtonDriver *b);
bool button_was_pressed(ButtonDriver *b);

#endif /* BUTTON_DRIVER_H */
