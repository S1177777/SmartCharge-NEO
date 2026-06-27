#ifndef SOLAR_MANAGER_H
#define SOLAR_MANAGER_H

#include "drivers/solar_driver.h"
#include "config.h"
#include <stdint.h>

typedef struct {
	SolarDriver   *driver;
	int64_t        last_read_time; /* ms */
} SolarManager;

void solar_manager_init(SolarManager *sm);
void solar_manager_update(SolarManager *sm);
float solar_manager_get_pv_power(const SolarManager *sm);
float solar_manager_get_batt_voltage(const SolarManager *sm);

#endif /* SOLAR_MANAGER_H */
