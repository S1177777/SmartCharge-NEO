#ifndef POWER_MANAGER_H
#define POWER_MANAGER_H

#include "drivers/relay_driver.h"
#include "drivers/current_sensor.h"
#include "config.h"
#include <zephyr/kernel.h>
#include <stdbool.h>

typedef struct {
	RelayDriver    *main_relay;
	RelayDriver    *fan_relay;
	CurrentSensor  *sensor;
	atomic_t        charging_requested; /* 跨线程/BLE 回调访问，用 atomic */
	bool            safety_cutoff;
	float           last_current;
} PowerManager;

void power_manager_init(PowerManager *pm);
void power_manager_update(PowerManager *pm);
void power_manager_set_charging(PowerManager *pm, bool state);
void power_manager_toggle(PowerManager *pm);
float power_manager_get_current(const PowerManager *pm);
const char *power_manager_get_status(const PowerManager *pm);

#endif /* POWER_MANAGER_H */
