#ifndef MQTT_SERVICE_H
#define MQTT_SERVICE_H

#include "managers/power_manager.h"
#include "managers/solar_manager.h"

/* MQTT service for Home Assistant integration.
 * Replaces PubSubClient: publishes JSON state every NETWORK_LOOP_MS,
 * subscribes to command topic for ON/OFF control, and configures LWT.
 */

void mqtt_service_init(PowerManager *pm, SolarManager *sm);
void mqtt_service_update(void);

#endif /* MQTT_SERVICE_H */
