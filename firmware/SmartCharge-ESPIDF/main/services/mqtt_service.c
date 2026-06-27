#include "mqtt_service.h"
#include "config.h"
#include "esp_log.h"
#include "mqtt_client.h"
#include "cJSON.h"
#include <string.h>
#include <stdio.h>

static const char *TAG = "mqtt_svc";

static esp_mqtt_client_handle_t s_client = NULL;
static PowerManager            *s_pm     = NULL;
static SolarManager            *s_sm     = NULL;
static bool                     s_connected = false;

/* ── MQTT event handler (replaces PubSubClient callback) ──── */

static void mqtt_event_handler(void *arg, esp_event_base_t base,
                               int32_t event_id, void *event_data)
{
    esp_mqtt_event_handle_t event = (esp_mqtt_event_handle_t)event_data;

    switch ((esp_mqtt_event_id_t)event_id) {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "MQTT connected");
        s_connected = true;
        /* Announce availability (mirrors PubSubClient publish retain=true) */
        esp_mqtt_client_publish(s_client, MQTT_TOPIC_AVAIL, "online", 0, 1, 1);
        /* Subscribe to command topic */
        esp_mqtt_client_subscribe(s_client, MQTT_TOPIC_CMD, 0);
        ESP_LOGI(TAG, "Subscribed to %s", MQTT_TOPIC_CMD);
        break;

    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGW(TAG, "MQTT disconnected");
        s_connected = false;
        break;

    case MQTT_EVENT_DATA:
        /* Handle incoming command: "ON" or "OFF" */
        if (event->topic_len > 0 && event->data_len > 0) {
            char topic[64] = {0};
            char payload[32] = {0};
            int tlen = event->topic_len < 63 ? event->topic_len : 63;
            int dlen = event->data_len  < 31 ? event->data_len  : 31;
            memcpy(topic,   event->topic, tlen);
            memcpy(payload, event->data,  dlen);

            ESP_LOGI(TAG, "MSG [%s]: %s", topic, payload);

            if (strcmp(topic, MQTT_TOPIC_CMD) == 0) {
                if (strcmp(payload, "ON") == 0) {
                    power_manager_set_charging(s_pm, true);
                } else if (strcmp(payload, "OFF") == 0) {
                    power_manager_set_charging(s_pm, false);
                }
            }
        }
        break;

    case MQTT_EVENT_ERROR:
        ESP_LOGE(TAG, "MQTT error");
        break;

    default:
        break;
    }
}

void mqtt_service_init(PowerManager *pm, SolarManager *sm)
{
#if ENABLE_MQTT
    s_pm = pm;
    s_sm = sm;

    /* Configure MQTT client with LWT (replaces PubSubClient connect will params) */
    esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri       = MQTT_BROKER_URI,
        .credentials.client_id    = MQTT_CLIENT_ID,
        .session.last_will.topic  = MQTT_TOPIC_AVAIL,
        .session.last_will.msg    = "offline",
        .session.last_will.retain = 1,
        .session.last_will.qos    = 1,
        .buffer.size              = 512,
    };

    s_client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_register_event(s_client, ESP_EVENT_ANY_ID,
                                   mqtt_event_handler, NULL);
    esp_mqtt_client_start(s_client);
    ESP_LOGI(TAG, "Init OK -> %s", MQTT_BROKER_URI);
#endif
}

/* Build and publish the state JSON payload (mirrors MQTTService::publishState). */
static void publish_state(void)
{
    float current  = power_manager_get_current(s_pm);
    bool  relay_on = (strcmp(power_manager_get_status(s_pm), "CHARGING") == 0);
    float pv_power = solar_manager_get_pv_power(s_sm);
    float batt_v   = solar_manager_get_batt_voltage(s_sm);
    float voltage  = batt_v * 10.0f;
    float power_kw = (voltage * current) / 1000.0f;

    cJSON *root = cJSON_CreateObject();
    cJSON_AddNumberToObject(root, "voltage",      voltage);
    cJSON_AddNumberToObject(root, "current",      current);
    cJSON_AddNumberToObject(root, "power",        power_kw);
    cJSON_AddNumberToObject(root, "pv_power",     pv_power);
    cJSON_AddNumberToObject(root, "batt_voltage", batt_v);
    cJSON_AddStringToObject(root, "relay",        relay_on ? "ON" : "OFF");
    char *payload = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);

    if (!payload) {
        return;
    }

    int msg_id = esp_mqtt_client_publish(s_client, MQTT_TOPIC_STATE,
                                         payload, 0, 0, 0);
    if (msg_id >= 0) {
        ESP_LOGI(TAG, "Published state (msg_id=%d): %s", msg_id, payload);
    } else {
        ESP_LOGW(TAG, "Publish failed");
    }
    cJSON_free(payload);
}

void mqtt_service_update(void)
{
#if ENABLE_MQTT
    if (!s_connected) {
        return;
    }
    publish_state();
#endif
}
