#ifndef BUTTON_DRIVER_H
#define BUTTON_DRIVER_H

#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* Notification bit sent to the hardware task on button press. */
#define BUTTON_NOTIF_BIT BIT(0)

/* Button driver using task notification for zero-latency ISR wakeup.
 * The hardware task receives xTaskNotifyFromISR and handles debounce itself,
 * eliminating the 20 ms polling delay of the flag-based approach.
 */
typedef struct {
    gpio_num_t   pin;
    TaskHandle_t hw_task;       /* Hardware task to notify on press */
    int64_t      last_press_us; /* Timestamp of last confirmed press (for debounce) */
} ButtonDriver;

/* hw_task must be set before button_init() is called. */
void button_init(ButtonDriver *b, gpio_num_t pin);

#endif /* BUTTON_DRIVER_H */
