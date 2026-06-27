#ifndef IOT_SERVICE_H
#define IOT_SERVICE_H

#include "managers/power_manager.h"
#include "managers/solar_manager.h"
#include <stdbool.h>

/* WiFi + HTTP REST telemetry service.
 * Replaces the Arduino IoTService (WiFiClient + HTTPClient + ArduinoJson).
 * Sends sensor data every NETWORK_LOOP_MS and returns a command ("START"/"STOP"/"NONE").
 */

void iot_service_init(void);
bool iot_service_is_connected(void);
void iot_service_update(PowerManager *pm, SolarManager *sm);

#endif /* IOT_SERVICE_H */
