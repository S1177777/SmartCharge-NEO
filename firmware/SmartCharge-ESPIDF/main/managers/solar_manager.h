#ifndef SOLAR_MANAGER_H
#define SOLAR_MANAGER_H

#include "drivers/solar_driver.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/timers.h"

/* Polls the solar driver every MODBUS_INTERVAL_MS milliseconds.
 * A software timer fires the semaphore; the hardware task polls it
 * non-blocking each iteration instead of comparing timestamps.
 */
typedef struct {
    SolarDriver       *driver;
    SemaphoreHandle_t  timer_sem;  /* Given by software timer every MODBUS_INTERVAL_MS */
    TimerHandle_t      timer;
} SolarManager;

void  solar_manager_init(SolarManager *sm);
void  solar_manager_update(SolarManager *sm);
float solar_manager_get_pv_power(const SolarManager *sm);
float solar_manager_get_batt_voltage(const SolarManager *sm);

#endif /* SOLAR_MANAGER_H */
