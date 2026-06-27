#include "current_sensor.h"
#include "config.h"
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <math.h>

LOG_MODULE_REGISTER(current_sensor, LOG_LEVEL_INF);

void current_sensor_init(CurrentSensor *cs)
{
	if (!adc_is_ready_dt(&cs->spec)) {
		LOG_ERR("ADC not ready");
		return;
	}
	adc_channel_setup_dt(&cs->spec);
	cs->last_reading = 0.0f;
	LOG_INF("CurrentSensor init OK");
}

float current_sensor_read(CurrentSensor *cs)
{
	int32_t sum = 0;
	int16_t buf;
	struct adc_sequence seq = {
		.buffer      = &buf,
		.buffer_size = sizeof(buf),
	};
	adc_sequence_init_dt(&cs->spec, &seq);

	for (int i = 0; i < ACS_SAMPLE_COUNT; i++) {
		int err = adc_read(cs->spec.dev, &seq);
		if (err == 0) {
			sum += buf;
		}
	}

	int32_t raw_avg = sum / ACS_SAMPLE_COUNT;

	/* 转换为毫伏，再转为伏 */
	int32_t mv = raw_avg;
	adc_raw_to_millivolts_dt(&cs->spec, &mv);
	float voltage = mv / 1000.0f;

	/* 计算电流 */
	float current = (voltage - ACS_ZERO_VOLTAGE) / ACS_SENSITIVITY;

	/* 底噪清零 */
	if (fabsf(current) < ACS_NOISE_FLOOR) {
		current = 0.0f;
	}
	current = fabsf(current);

	cs->last_reading = current;
	return current;
}

float current_sensor_get_last(const CurrentSensor *cs)
{
	return cs->last_reading;
}
