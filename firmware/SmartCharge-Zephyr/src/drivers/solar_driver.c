#include "solar_driver.h"
#include "config.h"
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(solar_driver, LOG_LEVEL_INF);

#if ENABLE_SOLAR

#include <zephyr/drivers/uart.h>
#include <zephyr/drivers/gpio.h>
#include <string.h>

/* RS485 DE 引脚（来自 overlay alias rs485-de） */
static const struct gpio_dt_spec rs485_de =
	GPIO_DT_SPEC_GET(DT_ALIAS(rs485_de), gpios);

/* ── Modbus RTU 工具函数 ─────────────────────────────────── */

static uint16_t crc16(const uint8_t *data, uint16_t len)
{
	uint16_t crc = 0xFFFF;
	for (uint16_t i = 0; i < len; i++) {
		crc ^= data[i];
		for (int b = 0; b < 8; b++) {
			if (crc & 0x0001) {
				crc = (crc >> 1) ^ 0xA001;
			} else {
				crc >>= 1;
			}
		}
	}
	return crc;
}

static void uart_write_bytes(const struct device *dev,
			     const uint8_t *buf, size_t len)
{
	for (size_t i = 0; i < len; i++) {
		uart_poll_out(dev, buf[i]);
	}
}

static int uart_read_bytes(const struct device *dev,
			   uint8_t *buf, size_t len, int timeout_ms)
{
	size_t received = 0;
	int64_t deadline = k_uptime_get() + timeout_ms;

	while (received < len && k_uptime_get() < deadline) {
		unsigned char c;
		if (uart_poll_in(dev, &c) == 0) {
			buf[received++] = c;
		}
	}
	return (int)received;
}

/* 读取 EPEVER 输入寄存器 0x3100，共 6 个 */
static bool modbus_read_input_regs(const struct device *dev,
				   uint16_t *regs, int count)
{
	uint8_t req[8];
	req[0] = MODBUS_SLAVE_ID;
	req[1] = 0x04;          /* Read Input Registers */
	req[2] = 0x31;          /* 起始地址高 */
	req[3] = 0x00;          /* 起始地址低 */
	req[4] = 0x00;          /* 寄存器数量高 */
	req[5] = (uint8_t)count;
	uint16_t crc = crc16(req, 6);
	req[6] = crc & 0xFF;
	req[7] = (crc >> 8) & 0xFF;

	/* 使能发送 */
	gpio_pin_set_dt(&rs485_de, 1);
	uart_write_bytes(dev, req, sizeof(req));
	/* 等待发送完成（115200bps，8字节约 0.7ms） */
	k_busy_wait(1000);
	gpio_pin_set_dt(&rs485_de, 0);

	/* 接收响应：1+1+1+count*2+2 = 5 + count*2 字节 */
	uint8_t resp[5 + 12];
	int rx_len = uart_read_bytes(dev, resp, 5 + count * 2, 100);
	if (rx_len < 5 + count * 2) {
		return false;
	}

	/* CRC 校验 */
	uint16_t rcrc = crc16(resp, rx_len - 2);
	uint16_t fcrc = resp[rx_len - 2] | ((uint16_t)resp[rx_len - 1] << 8);
	if (rcrc != fcrc) {
		return false;
	}

	/* 解析寄存器值（大端） */
	for (int i = 0; i < count; i++) {
		regs[i] = ((uint16_t)resp[3 + i * 2] << 8) | resp[4 + i * 2];
	}
	return true;
}

void solar_driver_init(SolarDriver *sd)
{
	if (!device_is_ready(sd->uart_dev)) {
		LOG_ERR("UART1 not ready for Modbus");
		return;
	}
	if (!gpio_is_ready_dt(&rs485_de)) {
		LOG_ERR("RS485 DE GPIO not ready");
		return;
	}
	gpio_pin_configure_dt(&rs485_de, GPIO_OUTPUT_INACTIVE);
	sd->pv_voltage = sd->pv_current = sd->pv_power = 0.0f;
	sd->batt_voltage = sd->batt_current = 0.0f;
	LOG_INF("SolarDriver init OK");
}

void solar_driver_read(SolarDriver *sd)
{
	uint16_t regs[6] = {0};
	if (!modbus_read_input_regs(sd->uart_dev, regs, 6)) {
		LOG_WRN("Modbus read failed");
		return;
	}
	sd->pv_voltage   = regs[0] / 100.0f;
	sd->pv_current   = regs[1] / 100.0f;
	sd->pv_power     = ((uint32_t)regs[3] << 16 | regs[2]) / 100.0f;
	sd->batt_voltage = regs[4] / 100.0f;
	sd->batt_current = regs[5] / 100.0f;
}

float solar_get_pv_power(const SolarDriver *sd)    { return sd->pv_power; }
float solar_get_batt_voltage(const SolarDriver *sd) { return sd->batt_voltage; }

#else /* ENABLE_SOLAR == 0 — 空实现 */

void solar_driver_init(SolarDriver *sd)   { (void)sd; }
void solar_driver_read(SolarDriver *sd)   { (void)sd; }
float solar_get_pv_power(const SolarDriver *sd)    { (void)sd; return 0.0f; }
float solar_get_batt_voltage(const SolarDriver *sd) { (void)sd; return 0.0f; }

#endif /* ENABLE_SOLAR */
