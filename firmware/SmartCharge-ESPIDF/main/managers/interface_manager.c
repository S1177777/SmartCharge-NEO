#include "interface_manager.h"
#include "config.h"
#include "esp_log.h"

static const char *TAG = "iface_mgr";

void interface_manager_init(InterfaceManager *im)
{
#if ENABLE_LED
    led_init(im->led);
#endif
    ESP_LOGI(TAG, "Init OK");
}

void interface_manager_update(InterfaceManager *im)
{
    /* Update LED to reflect charging state.
     * charging_active is owned by the hardware task, no lock needed here. */
#if ENABLE_LED
    if (im->pm->charging_active) {
        led_breathe(im->led);
    } else {
        led_off(im->led);
    }
#endif
}
