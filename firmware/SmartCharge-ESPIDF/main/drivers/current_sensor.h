#ifndef CURRENT_SENSOR_H
#define CURRENT_SENSOR_H

#include "driver/adc.h"

/* ACS712 current sensor driver using ESP-IDF ADC oneshot API. */
typedef struct {
    adc1_channel_t channel;
    float          last_reading; /* Last computed current value (A) */
} CurrentSensor;

void  current_sensor_init(CurrentSensor *cs, adc1_channel_t channel);
float current_sensor_read(CurrentSensor *cs);
float current_sensor_get_last(const CurrentSensor *cs);

#endif /* CURRENT_SENSOR_H */
