#ifndef CURRENT_SENSOR_H
#define CURRENT_SENSOR_H

#include <zephyr/drivers/adc.h>

typedef struct {
	const struct adc_dt_spec spec;
	float last_reading;
} CurrentSensor;

void current_sensor_init(CurrentSensor *cs);
float current_sensor_read(CurrentSensor *cs);
float current_sensor_get_last(const CurrentSensor *cs);

#endif /* CURRENT_SENSOR_H */
