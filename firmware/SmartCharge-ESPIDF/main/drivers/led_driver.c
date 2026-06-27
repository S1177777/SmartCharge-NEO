#include "led_driver.h"
#include "config.h"
#include "driver/ledc.h"
#include "esp_log.h"

static const char *TAG = "led";

/* Map brightness 0-255 to LEDC duty 0-255 (8-bit resolution). */
static void set_duty(int brightness)
{
    ledc_set_duty(LEDC_MODE_CFG, LEDC_CHANNEL_CFG, (uint32_t)brightness);
    ledc_update_duty(LEDC_MODE_CFG, LEDC_CHANNEL_CFG);
}

void led_init(LedDriver *l)
{
    l->brightness  = 0;
    l->fade_amount = LED_BREATHE_STEP;

    /* Configure LEDC timer */
    ledc_timer_config_t timer_cfg = {
        .speed_mode      = LEDC_MODE_CFG,
        .timer_num       = LEDC_TIMER_CFG,
        .duty_resolution = LEDC_DUTY_RES,
        .freq_hz         = LEDC_FREQUENCY,
        .clk_cfg         = LEDC_AUTO_CLK,
    };
    ledc_timer_config(&timer_cfg);

    /* Configure LEDC channel bound to PIN_BUTTON_LED */
    ledc_channel_config_t ch_cfg = {
        .gpio_num   = PIN_BUTTON_LED,
        .speed_mode = LEDC_MODE_CFG,
        .channel    = LEDC_CHANNEL_CFG,
        .timer_sel  = LEDC_TIMER_CFG,
        .duty       = 0,
        .hpoint     = 0,
    };
    ledc_channel_config(&ch_cfg);

    ESP_LOGI(TAG, "Init OK (pin %d)", PIN_BUTTON_LED);
}

void led_breathe(LedDriver *l)
{
    set_duty(l->brightness);

    l->brightness += l->fade_amount;

    /* Reverse direction at limits to create the breathe oscillation */
    if (l->brightness <= 0 || l->brightness >= 255) {
        l->fade_amount = -l->fade_amount;
    }
    if (l->brightness < 0)   { l->brightness = 0; }
    if (l->brightness > 255) { l->brightness = 255; }
}

void led_on(LedDriver *l)
{
    l->brightness = 255;
    set_duty(255);
}

void led_off(LedDriver *l)
{
    l->brightness = 0;
    set_duty(0);
}
