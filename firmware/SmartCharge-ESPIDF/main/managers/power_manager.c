#include "power_manager.h"
#include "config.h"
#include "esp_log.h"

static const char *TAG = "power_mgr";

/* Command queue capacity: 8 slots are enough to absorb rapid ON/OFF bursts. */
#define CMD_QUEUE_LEN 8

void power_manager_init(PowerManager *pm)
{
    pm->cmd_queue      = xQueueCreate(CMD_QUEUE_LEN, sizeof(uint8_t));
    pm->charging_active = false;
    pm->safety_cutoff  = false;
    pm->last_current   = 0.0f;

#if ENABLE_RELAYS
    relay_init(pm->main_relay, PIN_RELAY_MAIN);
    relay_init(pm->fan_relay,  PIN_RELAY_FAN);
#endif
#if ENABLE_SENSORS
    current_sensor_init(pm->sensor, PIN_SENSOR_ACS);
#endif
    ESP_LOGI(TAG, "Init OK (cmd_queue capacity=%d)", CMD_QUEUE_LEN);
}

void power_manager_update(PowerManager *pm)
{
    /* Drain all pending commands from the queue before acting.
     * This runs only in the hardware task, so charging_active needs no lock. */
    uint8_t cmd;
    while (xQueueReceive(pm->cmd_queue, &cmd, 0) == pdTRUE) {
        pm->charging_active = (cmd != 0);
        ESP_LOGD(TAG, "Command received: charging=%s",
                 pm->charging_active ? "ON" : "OFF");
    }

    /* Read sensor */
#if ENABLE_SENSORS
    pm->last_current = current_sensor_read(pm->sensor);
#endif

#if ENABLE_RELAYS
    /* Safety logic: run fan when current exceeds limit while relay is on */
    if (pm->last_current > SAFETY_CURRENT_LIMIT &&
        relay_get_state(pm->main_relay)) {
        relay_on(pm->fan_relay);
    } else {
        relay_off(pm->fan_relay);
    }

    /* Relay control */
    if (pm->charging_active && !pm->safety_cutoff) {
        relay_on(pm->main_relay);
    } else {
        relay_off(pm->main_relay);
        relay_off(pm->fan_relay);
    }
#endif
}

void power_manager_set_charging(PowerManager *pm, bool state)
{
    /* Thread-safe: xQueueSend can be called from any task or ISR. */
    uint8_t cmd = state ? 1 : 0;
    if (xQueueSend(pm->cmd_queue, &cmd, 0) != pdTRUE) {
        ESP_LOGW(TAG, "cmd_queue full, command dropped");
    }
}

void power_manager_toggle(PowerManager *pm)
{
    /* Only called from the hardware task, so charging_active is safe to read directly. */
    power_manager_set_charging(pm, !pm->charging_active);
}

float power_manager_get_current(const PowerManager *pm)
{
    return pm->last_current;
}

const char *power_manager_get_status(const PowerManager *pm)
{
    if (pm->safety_cutoff) {
        return "FAULT";
    }
#if ENABLE_RELAYS
    if (relay_get_state(pm->main_relay)) {
        return "CHARGING";
    }
#endif
    return "AVAILABLE";
}
