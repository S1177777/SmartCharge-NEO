#ifndef BLE_SERVICE_H
#define BLE_SERVICE_H

#include "managers/power_manager.h"
#include "managers/solar_manager.h"

void ble_service_init(PowerManager *pm, SolarManager *sm);

#endif /* BLE_SERVICE_H */
