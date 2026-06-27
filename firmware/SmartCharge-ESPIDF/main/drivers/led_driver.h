#ifndef LED_DRIVER_H
#define LED_DRIVER_H

#include <stdbool.h>

/* LED driver using LEDC peripheral for PWM breathe effect.
 * Brightness range 0-255 matches the original Arduino ledcWrite range.
 */
typedef struct {
    int brightness;  /* Current brightness 0-255 */
    int fade_amount; /* Step direction: +LED_BREATHE_STEP or -LED_BREATHE_STEP */
} LedDriver;

void led_init(LedDriver *l);
void led_breathe(LedDriver *l);
void led_on(LedDriver *l);
void led_off(LedDriver *l);

#endif /* LED_DRIVER_H */
