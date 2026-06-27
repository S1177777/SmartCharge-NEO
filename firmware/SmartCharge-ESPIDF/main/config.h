#ifndef CONFIG_H
#define CONFIG_H

#include "driver/gpio.h"
#include "driver/ledc.h"
#include "driver/adc.h"

/* ── GPIO pin assignments (ESP32 DevKit V1) ──────────────────
 * Kept identical to the original Config.h for hardware compatibility.
 */
#define PIN_RELAY_MAIN   GPIO_NUM_25  /* Main relay, active HIGH */
#define PIN_RELAY_FAN    GPIO_NUM_26  /* Fan relay, active HIGH  */
#define PIN_BUTTON_IN    GPIO_NUM_27  /* Momentary switch, internal pull-up */
#define PIN_BUTTON_LED   GPIO_NUM_14  /* Status LED, PWM output  */
#define PIN_RS485_DE     GPIO_NUM_4   /* RS485 driver enable     */
#define PIN_RS485_RX     GPIO_NUM_16  /* RS485 receive           */
#define PIN_RS485_TX     GPIO_NUM_17  /* RS485 transmit          */

/* ACS712 is on GPIO35 = ADC1 channel 7 */
#define PIN_SENSOR_ACS   ADC1_CHANNEL_7

/* ── ACS712 current sensor calibration ───────────────────────
 * Zero-current output voltage and sensitivity for 3.3V logic ACS712-05B.
 */
#define ACS_ZERO_VOLTAGE   1.496f   /* Voltage at 0A (V) */
#define ACS_SENSITIVITY    0.122f   /* V/A               */
#define ACS_SAMPLE_COUNT   50       /* Samples averaged per reading */
#define ACS_NOISE_FLOOR    0.05f    /* Readings below this are zeroed (A) */

/* ── LEDC PWM configuration (replaces Arduino ledcSetup) ─────
 * 8-bit resolution gives 0-255 duty range, matching the original breathe logic.
 */
#define LEDC_TIMER_CFG    LEDC_TIMER_0
#define LEDC_MODE_CFG     LEDC_LOW_SPEED_MODE
#define LEDC_CHANNEL_CFG  LEDC_CHANNEL_0
#define LEDC_DUTY_RES     LEDC_TIMER_8_BIT
#define LEDC_FREQUENCY    50U              /* 50 Hz, smooth PWM */
#define LED_BREATHE_STEP  5               /* Brightness step per update */

/* ── Safety threshold ────────────────────────────────────────*/
#define SAFETY_CURRENT_LIMIT  3.0f   /* Activate fan above this current (A) */

/* ── Timing parameters (ms) ─────────────────────────────────*/
#define HARDWARE_LOOP_MS    20    /* 50 Hz hardware task */
#define NETWORK_LOOP_MS   5000   /* Telemetry and MQTT publish interval */
#define MODBUS_INTERVAL_MS 2000  /* Solar controller poll interval */
#define DEBOUNCE_DELAY_MS    50  /* Button debounce window */

/* ── RS485 / Modbus ──────────────────────────────────────────*/
#define MODBUS_SLAVE_ID   1
#define RS485_BAUDRATE    115200

/* ── WiFi credentials ────────────────────────────────────────*/
#define WIFI_SSID         "test1"
#define WIFI_PASSWORD     "rylszzzz"

/* ── Backend REST API ────────────────────────────────────────*/
#define API_BASE_URL      "http://172.20.10.3:3000"
#define STATION_ID        1
#define IOT_API_KEY       "smartcharge-neo-secret-key-2024"

/* ── MQTT (Home Assistant) ───────────────────────────────────*/
#define MQTT_BROKER_URI   "mqtt://172.20.10.3:1883"
#define MQTT_CLIENT_ID    "smartcharge-station1"
#define MQTT_TOPIC_STATE  "smartcharge/station1/state"
#define MQTT_TOPIC_CMD    "smartcharge/station1/set"
#define MQTT_TOPIC_AVAIL  "smartcharge/station1/availability"

/* ── Feature flags (1 = enabled, 0 = disabled) ───────────────
 * Mirror the original Config.h flags exactly.
 */
#define ENABLE_WIFI     1
#define ENABLE_MQTT     1
#define ENABLE_RELAYS   1
#define ENABLE_SENSORS  0
#define ENABLE_BUTTON   0
#define ENABLE_LED      0
#define ENABLE_SOLAR    0

#endif /* CONFIG_H */
