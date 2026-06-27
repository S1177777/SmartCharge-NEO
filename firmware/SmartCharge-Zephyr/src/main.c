#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "config.h"
#include "drivers/relay_driver.h"
#include "drivers/button_driver.h"
#include "drivers/led_driver.h"
#include "drivers/current_sensor.h"
#include "drivers/solar_driver.h"
#include "managers/power_manager.h"
#include "managers/interface_manager.h"
#include "managers/solar_manager.h"
#include "services/ble_service.h"

LOG_MODULE_REGISTER(main, LOG_LEVEL_INF);

/* ── 驱动实例（从 DeviceTree overlay 获取引脚信息） ────────── */

static RelayDriver main_relay = {
	.spec = GPIO_DT_SPEC_GET(DT_ALIAS(relay_main), gpios),
};
static RelayDriver fan_relay = {
	.spec = GPIO_DT_SPEC_GET(DT_ALIAS(relay_fan), gpios),
};
static ButtonDriver charge_button = {
	.spec = GPIO_DT_SPEC_GET(DT_ALIAS(sw0), gpios),
};
static LedDriver status_led = {
	.spec = PWM_DT_SPEC_GET(DT_ALIAS(pwm_led0)),
	.brightness = 0,
	.fade_amount = LED_BREATHE_STEP,
};
static CurrentSensor acs712 = {
	.spec = ADC_DT_SPEC_GET(DT_PATH(adc, channel_0)),
};
static SolarDriver solar_drv = {
#if ENABLE_SOLAR
	.uart_dev = DEVICE_DT_GET(DT_NODELABEL(uart1)),
#endif
};

/* ── 管理器实例 ──────────────────────────────────────────── */

static PowerManager power_mgr = {
	.main_relay = &main_relay,
	.fan_relay  = &fan_relay,
	.sensor     = &acs712,
};
static InterfaceManager iface_mgr = {
	.button = &charge_button,
	.led    = &status_led,
	.pm     = &power_mgr,
};
static SolarManager solar_mgr = {
	.driver = &solar_drv,
};

/* ── 硬件线程（替代 ESP32 TaskHardware，Core1，20ms 周期） ── */

static void hardware_thread_fn(void *a, void *b, void *c)
{
	ARG_UNUSED(a); ARG_UNUSED(b); ARG_UNUSED(c);

	LOG_INF("Hardware thread started");

	power_manager_init(&power_mgr);
	interface_manager_init(&iface_mgr);
	solar_manager_init(&solar_mgr);

	while (1) {
		interface_manager_update(&iface_mgr);
		power_manager_update(&power_mgr);
		solar_manager_update(&solar_mgr);
		k_msleep(HARDWARE_LOOP_MS);
	}
}

/* 硬件线程：4096 字节栈，优先级 2，启动时立即运行 */
K_THREAD_DEFINE(hw_tid, 4096,
		hardware_thread_fn, NULL, NULL, NULL,
		2, 0, 0);

/* ── 主函数 ──────────────────────────────────────────────── */

int main(void)
{
	LOG_INF("--- SmartCharge NEO Booting (nRF52840-DK + Zephyr) ---");

	/* 自检：主继电器 ON 2s → OFF（与原 SmartCharge.ino 一致） */
#if ENABLE_RELAYS
	relay_init(&main_relay);
	LOG_INF("Self-Test: Main Relay ON (2s)...");
	relay_on(&main_relay);
	k_msleep(2000);
	relay_off(&main_relay);
	LOG_INF("Self-Test: Main Relay OFF");
#endif

	/* 启动 BLE GATT 服务（替代 WiFi + MQTT） */
#if ENABLE_BLE
	ble_service_init(&power_mgr, &solar_mgr);
#endif

	/* 硬件线程已由 K_THREAD_DEFINE 自动启动，无需额外操作 */
	LOG_INF("System Started (BLE GATT Server active)");
	return 0;
}
