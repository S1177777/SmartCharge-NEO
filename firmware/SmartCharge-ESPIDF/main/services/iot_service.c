#include "iot_service.h"
#include "config.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "nvs_flash.h"
#include "esp_http_client.h"
#include "cJSON.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include <string.h>
#include <stdio.h>

static const char *TAG = "iot_svc";

#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT      BIT1
#define WIFI_MAX_RETRIES   10

static EventGroupHandle_t s_wifi_event_group;
static int                s_retry_count = 0;
static bool               s_connected   = false;

/* ── WiFi event handler ──────────────────────────────────── */

static void wifi_event_handler(void *arg, esp_event_base_t base,
                               int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        s_connected = false;
        if (s_retry_count < WIFI_MAX_RETRIES) {
            esp_wifi_connect();
            s_retry_count++;
            ESP_LOGW(TAG, "WiFi disconnected, retrying (%d/%d)",
                     s_retry_count, WIFI_MAX_RETRIES);
        } else {
            xEventGroupSetBits(s_wifi_event_group, WIFI_FAIL_BIT);
        }
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)data;
        ESP_LOGI(TAG, "WiFi connected! IP: " IPSTR, IP2STR(&event->ip_info.ip));
        s_retry_count = 0;
        s_connected   = true;
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
    }
}

void iot_service_init(void)
{
#if ENABLE_WIFI
    /* NVS is required by the WiFi driver */
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        nvs_flash_init();
    }

    s_wifi_event_group = xEventGroupCreate();
    esp_netif_init();
    esp_event_loop_create_default();
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t init_cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&init_cfg);

    esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event_handler, NULL);
    esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event_handler, NULL);

    wifi_config_t wifi_cfg = {
        .sta = {
            .ssid     = WIFI_SSID,
            .password = WIFI_PASSWORD,
        },
    };
    esp_wifi_set_mode(WIFI_MODE_STA);
    esp_wifi_set_config(WIFI_IF_STA, &wifi_cfg);
    esp_wifi_start();

    ESP_LOGI(TAG, "Connecting to WiFi \"%s\"...", WIFI_SSID);

    /* Block until connected or failed (10 second timeout) */
    EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group,
                                           WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
                                           pdFALSE, pdFALSE,
                                           pdMS_TO_TICKS(10000));
    if (!(bits & WIFI_CONNECTED_BIT)) {
        ESP_LOGE(TAG, "WiFi connection failed");
    }
#endif
}

bool iot_service_is_connected(void)
{
#if ENABLE_WIFI
    return s_connected;
#else
    return false;
#endif
}

/* ── HTTP telemetry ──────────────────────────────────────── */

static char s_api_url[128];
static char s_response_buf[512];

/* Map internal status strings to backend API status values. */
static const char *map_status(const char *status)
{
    if (strcmp(status, "CHARGING") == 0) { return "OCCUPIED"; }
    if (strcmp(status, "FAULT")    == 0) { return "FAULT"; }
    return "AVAILABLE";
}

/* HTTP client event handler: capture response body. */
static esp_err_t http_event_handler(esp_http_client_event_t *evt)
{
    if (evt->event_id == HTTP_EVENT_ON_DATA && evt->data_len > 0) {
        int copy = evt->data_len;
        if (copy > (int)(sizeof(s_response_buf) - 1)) {
            copy = sizeof(s_response_buf) - 1;
        }
        memcpy(s_response_buf, evt->data, copy);
        s_response_buf[copy] = '\0';
    }
    return ESP_OK;
}

static void send_telemetry_and_execute(PowerManager *pm, SolarManager *sm)
{
    float current    = power_manager_get_current(pm);
    const char *sts  = power_manager_get_status(pm);
    float pv_power   = solar_manager_get_pv_power(sm);
    float batt_v     = solar_manager_get_batt_voltage(sm);
    float voltage    = batt_v * 10.0f;
    float power_kw   = (voltage * current) / 1000.0f;

    /* Build JSON payload (mirrors original HTTPClient POST body) */
    cJSON *root = cJSON_CreateObject();
    cJSON_AddNumberToObject(root, "voltage",     voltage);
    cJSON_AddNumberToObject(root, "current",     current);
    cJSON_AddNumberToObject(root, "power",       power_kw);
    cJSON_AddNumberToObject(root, "pvPower",     pv_power);
    cJSON_AddNumberToObject(root, "battVoltage", batt_v);
    char device_id[32];
    snprintf(device_id, sizeof(device_id), "esp32-station-%d", STATION_ID);
    cJSON_AddStringToObject(root, "deviceId", device_id);
    cJSON_AddStringToObject(root, "status",   map_status(sts));
    char *body = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);

    if (!body) {
        return;
    }

    snprintf(s_api_url, sizeof(s_api_url),
             "%s/api/iot/stations/%d", API_BASE_URL, STATION_ID);

    s_response_buf[0] = '\0';

    esp_http_client_config_t http_cfg = {
        .url            = s_api_url,
        .method         = HTTP_METHOD_POST,
        .event_handler  = http_event_handler,
        .timeout_ms     = 5000,
    };
    esp_http_client_handle_t client = esp_http_client_init(&http_cfg);
    esp_http_client_set_header(client, "Content-Type", "application/json");
    esp_http_client_set_header(client, "x-api-key",    IOT_API_KEY);
    esp_http_client_set_post_field(client, body, (int)strlen(body));

    esp_err_t err = esp_http_client_perform(client);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "POST %s -> HTTP %d",
                 s_api_url, esp_http_client_get_status_code(client));

        /* Parse response command field (mirrors original ArduinoJson parsing) */
        if (strlen(s_response_buf) > 0) {
            cJSON *resp = cJSON_Parse(s_response_buf);
            if (resp) {
                /* Try "command" at root level */
                cJSON *cmd_node = cJSON_GetObjectItem(resp, "command");
                /* Try "data.command" nested */
                if (!cmd_node) {
                    cJSON *data = cJSON_GetObjectItem(resp, "data");
                    if (data) {
                        cmd_node = cJSON_GetObjectItem(data, "command");
                    }
                }
                if (cmd_node && cJSON_IsString(cmd_node)) {
                    const char *cmd = cmd_node->valuestring;
                    ESP_LOGI(TAG, "Command received: %s", cmd);
                    if (strcmp(cmd, "START") == 0) {
                        power_manager_set_charging(pm, true);
                    } else if (strcmp(cmd, "STOP") == 0) {
                        power_manager_set_charging(pm, false);
                    }
                }
                cJSON_Delete(resp);
            }
        }
    } else {
        ESP_LOGE(TAG, "HTTP POST failed: %s", esp_err_to_name(err));
    }

    esp_http_client_cleanup(client);
    cJSON_free(body);
}

void iot_service_update(PowerManager *pm, SolarManager *sm)
{
#if ENABLE_WIFI
    if (!s_connected) {
        ESP_LOGW(TAG, "WiFi not connected, skipping telemetry");
        return;
    }
    send_telemetry_and_execute(pm, sm);
#endif
}
