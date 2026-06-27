#ifndef INTERFACE_MANAGER_H
#define INTERFACE_MANAGER_H

#include "drivers/button_driver.h"
#include "drivers/led_driver.h"
#include "managers/power_manager.h"

typedef struct {
	ButtonDriver   *button;
	LedDriver      *led;
	PowerManager   *pm;
} InterfaceManager;

void interface_manager_init(InterfaceManager *im);
void interface_manager_update(InterfaceManager *im);

#endif /* INTERFACE_MANAGER_H */
