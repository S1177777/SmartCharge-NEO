#include "interface_manager.h"
#include "config.h"
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(interface_manager, LOG_LEVEL_INF);

void interface_manager_init(InterfaceManager *im)
{
#if ENABLE_BUTTON
	button_init(im->button);
#endif
#if ENABLE_LED
	led_init(im->led);
#endif
	LOG_INF("InterfaceManager init OK");
}

void interface_manager_update(InterfaceManager *im)
{
	/* 按钮处理 */
#if ENABLE_BUTTON
	button_update(im->button);
	if (button_was_pressed(im->button)) {
		power_manager_toggle(im->pm);
	}
#endif

	/* LED 反馈 */
#if ENABLE_LED
	bool charging = (bool)atomic_get(&im->pm->charging_requested);
	if (charging) {
		led_breathe(im->led);
	} else {
		led_off(im->led);
	}
#endif
}
