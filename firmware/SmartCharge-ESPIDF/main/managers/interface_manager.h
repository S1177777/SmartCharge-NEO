#ifndef INTERFACE_MANAGER_H
#define INTERFACE_MANAGER_H

#include "drivers/led_driver.h"
#include "managers/power_manager.h"

/* Manages LED output to reflect charging state.
 * Button press is handled directly in the hardware task via task notification,
 * so ButtonDriver is no longer part of InterfaceManager.
 */
typedef struct {
    LedDriver    *led;
    PowerManager *pm;
} InterfaceManager;

void interface_manager_init(InterfaceManager *im);
void interface_manager_update(InterfaceManager *im);

#endif /* INTERFACE_MANAGER_H */
