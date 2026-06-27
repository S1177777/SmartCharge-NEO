#ifndef SOLAR_DRIVER_H
#define SOLAR_DRIVER_H

/* EPEVER solar charge controller driver via RS485 Modbus RTU.
 * When ENABLE_SOLAR=0 all functions are empty stubs.
 */
typedef struct {
    float pv_voltage;
    float pv_current;
    float pv_power;
    float batt_voltage;
    float batt_current;
} SolarDriver;

void  solar_driver_init(SolarDriver *sd);
void  solar_driver_read(SolarDriver *sd);
float solar_get_pv_power(const SolarDriver *sd);
float solar_get_batt_voltage(const SolarDriver *sd);

#endif /* SOLAR_DRIVER_H */
