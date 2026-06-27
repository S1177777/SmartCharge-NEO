#include "button_driver.h"
#include "esp_log.h"

static const char *TAG = "button";

/* ISR: notify the hardware task immediately on falling edge.
 * portYIELD_FROM_ISR ensures the task preempts if it has higher priority. */
static void IRAM_ATTR button_isr_handler(void *arg)
{
    ButtonDriver *b = (ButtonDriver *)arg;
    BaseType_t higher_prio_woken = pdFALSE;
    xTaskNotifyFromISR(b->hw_task, BUTTON_NOTIF_BIT, eSetBits, &higher_prio_woken);
    portYIELD_FROM_ISR(higher_prio_woken);
}

void button_init(ButtonDriver *b, gpio_num_t pin)
{
    b->pin          = pin;
    b->last_press_us = 0;
    /* hw_task must already be set by the caller (hardware task) */

    gpio_config_t cfg = {
        .pin_bit_mask = (1ULL << pin),
        .mode         = GPIO_MODE_INPUT,
        .pull_up_en   = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_NEGEDGE,
    };
    gpio_config(&cfg);

    gpio_install_isr_service(0);
    gpio_isr_handler_add(pin, button_isr_handler, b);

    ESP_LOGI(TAG, "Init OK (pin %d, task-notification mode)", pin);
}
