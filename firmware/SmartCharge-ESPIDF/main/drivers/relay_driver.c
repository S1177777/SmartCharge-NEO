#include "relay_driver.h"
#include "esp_log.h"

static const char *TAG = "relay";

void relay_init(RelayDriver *r, gpio_num_t pin)
{
    r->pin   = pin;
    r->state = false;

    gpio_config_t cfg = {
        .pin_bit_mask = (1ULL << pin),
        .mode         = GPIO_MODE_OUTPUT,
        .pull_up_en   = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };
    gpio_config(&cfg);
    gpio_set_level(pin, 0); /* Start with relay off */
    ESP_LOGI(TAG, "Init OK (pin %d)", pin);
}

void relay_on(RelayDriver *r)
{
    gpio_set_level(r->pin, 1);
    r->state = true;
}

void relay_off(RelayDriver *r)
{
    gpio_set_level(r->pin, 0);
    r->state = false;
}

bool relay_get_state(const RelayDriver *r)
{
    return r->state;
}
