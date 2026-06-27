#include "power_manager.h"
#include <zephyr/logging/log.h>
#include <string.h>

LOG_MODULE_REGISTER(power_manager, LOG_LEVEL_INF);

void power_manager_init(PowerManager *pm)
{
#if ENABLE_RELAYS
	relay_init(pm->main_relay);
	relay_init(pm->fan_relay);
#endif
#if ENABLE_SENSORS
	current_sensor_init(pm->sensor);
#endif
	atomic_set(&pm->charging_requested, 0);
	pm->safety_cutoff = false;
	pm->last_current  = 0.0f;
	LOG_INF("PowerManager init OK");
}

void power_manager_update(PowerManager *pm)
{
	/* 读取传感器 */
#if ENABLE_SENSORS
	pm->last_current = current_sensor_read(pm->sensor);
#endif

	bool charging = (bool)atomic_get(&pm->charging_requested);

#if ENABLE_RELAYS
	/* 安全逻辑：电流超限时打开风扇 */
	if (pm->last_current > SAFETY_CURRENT_LIMIT &&
	    relay_get_state(pm->main_relay)) {
		relay_on(pm->fan_relay);
	} else {
		relay_off(pm->fan_relay);
	}

	/* 控制逻辑 */
	if (charging && !pm->safety_cutoff) {
		relay_on(pm->main_relay);
	} else {
		relay_off(pm->main_relay);
		relay_off(pm->fan_relay);
	}
#endif
}

void power_manager_set_charging(PowerManager *pm, bool state)
{
	atomic_set(&pm->charging_requested, state ? 1 : 0);
}

void power_manager_toggle(PowerManager *pm)
{
	int cur = atomic_get(&pm->charging_requested);
	atomic_set(&pm->charging_requested, cur ? 0 : 1);
}

float power_manager_get_current(const PowerManager *pm)
{
	return pm->last_current;
}

const char *power_manager_get_status(const PowerManager *pm)
{
	if (pm->safety_cutoff) {
		return "FAULT";
	}
#if ENABLE_RELAYS
	if (relay_get_state(pm->main_relay)) {
		return "CHARGING";
	}
#endif
	return "AVAILABLE";
}
