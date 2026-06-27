#ifndef RELAY_DRIVER_H
#define RELAY_DRIVER_H

#include "driver/gpio.h"
#include <stdbool.h>

/* Relay driver wrapping a single GPIO output pin. */
typedef struct {
    gpio_num_t pin;
    bool       state;
} RelayDriver;

void relay_init(RelayDriver *r, gpio_num_t pin);
void relay_on(RelayDriver *r);
void relay_off(RelayDriver *r);
bool relay_get_state(const RelayDriver *r);

#endif /* RELAY_DRIVER_H */
