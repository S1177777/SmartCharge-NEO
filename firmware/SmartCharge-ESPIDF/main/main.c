#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "freertos/timers.h"
#include "esp_log.h"
#include "esp_timer.h"

#include "config.h"
#include "drivers/relay_driver.h"
#include "drivers/button_driver.h"
#include "drivers/led_driver.h"
#include "drivers/current_sensor.h"
#include "drivers/solar_driver.h"
#include "managers/power_manager.h"
#include "managers/interface_manager.h"
#include "managers/solar_manager.h"
#include "services/iot_service.h"
#include "services/mqtt_service.h"

static const char *TAG = "main";

/* ── Driver instances ────────────────────────────────────────*/
static RelayDriver    g_main_relay;
static RelayDriver    g_fan_relay;
static ButtonDriver   g_button;
static LedDriver      g_led;
static CurrentSensor  g_acs;
static SolarDriver    g_solar_drv;

/* ── Manager instances ───────────────────────────────────────*/
static PowerManager g_power_mgr = {
    .main_relay = &g_main_relay,
    .fan_relay  = &g_fan_relay,
    .sensor     = &g_acs,
};
static InterfaceManager g_iface_mgr = {
    .led = &g_led,
    .pm  = &g_power_mgr,
};
static SolarManager g_solar_mgr = {
    .driver = &g_solar_drv,
};

/* ── Network task timing (software timer + binary semaphore) ─
 * Timer fires every NETWORK_LOOP_MS; semaphore wakes the network task.
 * This replaces the blocking vTaskDelay(5000) so the task can respond
 * to other events (e.g., immediate commands) without waiting a full 5 s.
 */
static SemaphoreHandle_t s_net_sem;

static void net_timer_cb(TimerHandle_t xTimer)
{
    xSemaphoreGive(s_net_sem);
}

/* ── Hardware task (Core 1, priority 2) ─────────────────────
 * Uses xTaskNotifyWait with a 20 ms timeout instead of vTaskDelay,
 * so it wakes immediately on button press but still ticks at 50 Hz.
 */
static void task_hardware(void *arg)
{
    /* Store own handle so the button ISR can notify this task. */
    g_button.hw_task = xTaskGetCurrentTaskHandle();

    power_manager_init(&g_power_mgr);

#if ENABLE_BUTTON
    button_init(&g_button, PIN_BUTTON_IN);
#endif
    interface_manager_init(&g_iface_mgr);
    solar_manager_init(&g_solar_mgr);

    ESP_LOGI(TAG, "Hardware task running on core %d", xPortGetCoreID());

    while (1) {
        /* Block for up to HARDWARE_LOOP_MS; wake early if button fires. */
        uint32_t notif_val = 0;
        xTaskNotifyWait(0, ULONG_MAX, &notif_val,
                        pdMS_TO_TICKS(HARDWARE_LOOP_MS));

        /* Handle button press: debounce inside the task (no polling needed). */
#if ENABLE_BUTTON
        if (notif_val & BUTTON_NOTIF_BIT) {
            int64_t now_us = esp_timer_get_time();
            if ((now_us - g_button.last_press_us) >=
                (int64_t)DEBOUNCE_DELAY_MS * 1000LL) {
                g_button.last_press_us = now_us;
                power_manager_toggle(&g_power_mgr);
            }
        }
#endif

        /* Regular hardware updates */
        power_manager_update(&g_power_mgr);
        interface_manager_update(&g_iface_mgr);
        solar_manager_update(&g_solar_mgr);
    }
}

/* ── Network task (Core 0, priority 1) ──────────────────────
 * Waits on a semaphore given by the software timer every NETWORK_LOOP_MS.
 * Replacing vTaskDelay decouples the timing from the work: the task could
 * later be extended to also wait on an immediate-command notification.
 */
static void task_network(void *arg)
{
    /* Create telemetry timer and semaphore inside the task so they are
     * associated with the network task's execution context. */
    s_net_sem = xSemaphoreCreateBinary();
    TimerHandle_t net_timer = xTimerCreate(
        "telemetry",
        pdMS_TO_TICKS(NETWORK_LOOP_MS),
        pdTRUE,     /* Auto-reload */
        NULL,
        net_timer_cb);
    xTimerStart(net_timer, 0);

    iot_service_init();
#if ENABLE_MQTT
    mqtt_service_init(&g_power_mgr, &g_solar_mgr);
#endif

    ESP_LOGI(TAG, "Network task running on core %d", xPortGetCoreID());

    while (1) {
        /* Block until timer fires — no CPU burned while waiting. */
        xSemaphoreTake(s_net_sem, portMAX_DELAY);

        iot_service_update(&g_power_mgr, &g_solar_mgr);
#if ENABLE_MQTT
        mqtt_service_update();
#endif
    }
}

/* ── Entry point ─────────────────────────────────────────────*/
void app_main(void)
{
    ESP_LOGI(TAG, "--- SmartCharge NEO Booting (ESP-IDF) ---");

    /* Self-test: energise main relay for 2 s then release */
#if ENABLE_RELAYS
    relay_init(&g_main_relay, PIN_RELAY_MAIN);
    relay_init(&g_fan_relay,  PIN_RELAY_FAN);
    ESP_LOGI(TAG, "Self-Test: Main Relay ON (2s)...");
    relay_on(&g_main_relay);
    vTaskDelay(pdMS_TO_TICKS(2000));
    relay_off(&g_main_relay);
    ESP_LOGI(TAG, "Self-Test: Main Relay OFF");
#endif

    /* Hardware task: real-time GPIO / ADC / PWM control, pinned to Core 1. */
    xTaskCreatePinnedToCore(task_hardware, "hw_task",
                            4096, NULL, 2, NULL, 1);

    /* Network task: WiFi / HTTP / MQTT, pinned to Core 0. */
#if ENABLE_WIFI
    xTaskCreatePinnedToCore(task_network, "net_task",
                            8192, NULL, 1, NULL, 0);
#endif

    ESP_LOGI(TAG, "System started (FreeRTOS: queue + SW timers + task notify)");
}
