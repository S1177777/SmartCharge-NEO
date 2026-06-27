#include "solar_manager.h"
#include "config.h"
#include "esp_log.h"

static const char *TAG = "solar_mgr";

/* Software timer callback: give the semaphore so hardware task triggers a read. */
static void solar_timer_cb(TimerHandle_t xTimer)
{
    SolarManager *sm = (SolarManager *)pvTimerGetTimerID(xTimer);
    xSemaphoreGive(sm->timer_sem);
}

void solar_manager_init(SolarManager *sm)
{
    sm->timer_sem = xSemaphoreCreateBinary();

    /* Auto-reload timer: fires every MODBUS_INTERVAL_MS ms. */
    sm->timer = xTimerCreate("modbus",
                             pdMS_TO_TICKS(MODBUS_INTERVAL_MS),
                             pdTRUE,           /* Auto-reload */
                             sm,               /* pvTimerID = pointer to SolarManager */
                             solar_timer_cb);
    xTimerStart(sm->timer, 0);

#if ENABLE_SOLAR
    solar_driver_init(sm->driver);
#endif
    ESP_LOGI(TAG, "Init OK (poll every %d ms via SW timer)", MODBUS_INTERVAL_MS);
}

void solar_manager_update(SolarManager *sm)
{
    /* Non-blocking take: returns immediately if timer has not yet fired. */
#if ENABLE_SOLAR
    if (xSemaphoreTake(sm->timer_sem, 0) == pdTRUE) {
        solar_driver_read(sm->driver);
    }
#else
    (void)sm;
#endif
}

float solar_manager_get_pv_power(const SolarManager *sm)
{
#if ENABLE_SOLAR
    return solar_get_pv_power(sm->driver);
#else
    (void)sm; return 0.0f;
#endif
}

float solar_manager_get_batt_voltage(const SolarManager *sm)
{
#if ENABLE_SOLAR
    return solar_get_batt_voltage(sm->driver);
#else
    (void)sm; return 0.0f;
#endif
}
