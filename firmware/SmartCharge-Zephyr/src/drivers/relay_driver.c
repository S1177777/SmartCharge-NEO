#include "relay_driver.h"
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(relay_driver, LOG_LEVEL_INF);

void relay_init(RelayDriver *r)
{
	if (!gpio_is_ready_dt(&r->spec)) {
		LOG_ERR("Relay GPIO not ready");
		return;
	}
	gpio_pin_configure_dt(&r->spec, GPIO_OUTPUT_INACTIVE);
	r->state = false;
	LOG_INF("Relay init OK (pin %d)", r->spec.pin);
}

void relay_on(RelayDriver *r)
{
	gpio_pin_set_dt(&r->spec, 1);
	r->state = true;
}

void relay_off(RelayDriver *r)
{
	gpio_pin_set_dt(&r->spec, 0);
	r->state = false;
}

bool relay_get_state(const RelayDriver *r)
{
	return r->state;
}
