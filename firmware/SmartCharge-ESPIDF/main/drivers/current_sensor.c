#include "current_sensor.h"
#include "config.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_log.h"
#include <math.h>

static const char *TAG = "current_sensor";

static adc_oneshot_unit_handle_t s_adc_handle;
static adc_cali_handle_t         s_cali_handle;
static bool                      s_cali_ok = false;

void current_sensor_init(CurrentSensor *cs, adc1_channel_t channel)
{
    cs->channel      = channel;
    cs->last_reading = 0.0f;

    /* Configure ADC unit 1 */
    adc_oneshot_unit_init_cfg_t unit_cfg = {
        .unit_id = ADC_UNIT_1,
    };
    adc_oneshot_new_unit(&unit_cfg, &s_adc_handle);

    /* Configure the channel: 12dB attenuation covers 0-3.9V (ACS712 range) */
    adc_oneshot_chan_cfg_t chan_cfg = {
        .atten    = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_12,
    };
    adc_oneshot_config_channel(s_adc_handle, (adc_channel_t)channel, &chan_cfg);

    /* Attempt voltage calibration for accurate millivolt conversion */
    adc_cali_curve_fitting_config_t cali_cfg = {
        .unit_id  = ADC_UNIT_1,
        .atten    = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_12,
    };
    esp_err_t err = adc_cali_create_scheme_curve_fitting(&cali_cfg, &s_cali_handle);
    s_cali_ok = (err == ESP_OK);

    ESP_LOGI(TAG, "Init OK (channel %d, calibration %s)",
             channel, s_cali_ok ? "enabled" : "disabled");
}

float current_sensor_read(CurrentSensor *cs)
{
    int32_t sum = 0;

    /* Average ACS_SAMPLE_COUNT raw readings to reduce noise */
    for (int i = 0; i < ACS_SAMPLE_COUNT; i++) {
        int raw = 0;
        adc_oneshot_read(s_adc_handle, (adc_channel_t)cs->channel, &raw);
        sum += raw;
    }
    int32_t raw_avg = sum / ACS_SAMPLE_COUNT;

    /* Convert raw to millivolts */
    int mv = 0;
    if (s_cali_ok) {
        adc_cali_raw_to_voltage(s_cali_handle, raw_avg, &mv);
    } else {
        /* Fallback linear conversion: 3300 mV / 4095 */
        mv = (int)((raw_avg * 3300) / 4095);
    }

    float voltage = mv / 1000.0f;
    float current = (voltage - ACS_ZERO_VOLTAGE) / ACS_SENSITIVITY;

    /* Zero out noise floor */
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
