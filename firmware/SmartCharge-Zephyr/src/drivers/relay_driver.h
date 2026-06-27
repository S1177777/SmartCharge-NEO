#ifndef RELAY_DRIVER_H
#define RELAY_DRIVER_H

#include <zephyr/drivers/gpio.h>
#include <stdbool.h>

typedef struct {
	const struct gpio_dt_spec spec;
	bool state;
} RelayDriver;

void relay_init(RelayDriver *r);
void relay_on(RelayDriver *r);
void relay_off(RelayDriver *r);
bool relay_get_state(const RelayDriver *r);

#endif /* RELAY_DRIVER_H */
