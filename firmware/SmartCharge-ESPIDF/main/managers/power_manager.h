#ifndef POWER_MANAGER_H
#define POWER_MANAGER_H

#include "drivers/relay_driver.h"
#include "drivers/current_sensor.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include <stdbool.h>

/* Manages charging relay control, safety cutoff, and current monitoring.
 *
 * Cross-task command passing uses a FreeRTOS queue instead of a spinlock:
 *   - Network task (MQTT / HTTP) calls power_manager_set_charging() → xQueueSend
 *   - Hardware task calls power_manager_update() → drains queue with xQueueReceive
 * charging_active is owned exclusively by the hardware task, so no mutex is needed.
 */
typedef struct {
    RelayDriver   *main_relay;
    RelayDriver   *fan_relay;
    CurrentSensor *sensor;
    QueueHandle_t  cmd_queue;      /* Receives uint8_t: 1=ON, 0=OFF */
    bool           charging_active; /* Written only by hw task via queue drain */
    bool           safety_cutoff;
    float          last_current;
} PowerManager;

void        power_manager_init(PowerManager *pm);
void        power_manager_update(PowerManager *pm);
void        power_manager_set_charging(PowerManager *pm, bool state);
void        power_manager_toggle(PowerManager *pm);
float       power_manager_get_current(const PowerManager *pm);
const char *power_manager_get_status(const PowerManager *pm);

#endif /* POWER_MANAGER_H */
