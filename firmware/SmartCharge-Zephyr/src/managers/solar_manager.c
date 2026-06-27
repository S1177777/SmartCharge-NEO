#include "solar_manager.h"
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(solar_manager, LOG_LEVEL_INF);

void solar_manager_init(SolarManager *sm)
{
#if ENABLE_SOLAR
	solar_driver_init(sm->driver);
#endif
	sm->last_read_time = 0;
	LOG_INF("SolarManager init OK");
}

void solar_manager_update(SolarManager *sm)
{
#if ENABLE_SOLAR
	int64_t now = k_uptime_get();
	if ((now - sm->last_read_time) >= MODBUS_INTERVAL_MS) {
		solar_driver_read(sm->driver);
		sm->last_read_time = now;
	}
#else
	(void)sm;
#endif
}

float solar_manager_get_pv_power(const SolarManager *sm)
{
#if ENABLE_SOLAR
	return solar_get_pv_power(sm->driver);
#else
	(void)sm;
	return 0.0f;
#endif
}

float solar_manager_get_batt_voltage(const SolarManager *sm)
{
#if ENABLE_SOLAR
	return solar_get_batt_voltage(sm->driver);
#else
	(void)sm;
	return 0.0f;
#endif
}
