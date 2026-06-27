#include "solar_driver.h"
#include "config.h"
#include "esp_log.h"

static const char *TAG = "solar";

#if ENABLE_SOLAR

#include "driver/uart.h"
#include "driver/gpio.h"
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define UART_PORT UART_NUM_2
#define UART_BUF  256

/* Compute Modbus RTU CRC-16 checksum. */
static uint16_t crc16(const uint8_t *data, uint16_t len)
{
    uint16_t crc = 0xFFFF;
    for (uint16_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++) {
            crc = (crc & 1) ? (crc >> 1) ^ 0xA001 : (crc >> 1);
        }
    }
    return crc;
}

/* Read input registers starting at address 0x3100 (EPEVER live data). */
static bool modbus_read_input_regs(uint16_t *regs, int count)
{
    uint8_t req[8];
    req[0] = MODBUS_SLAVE_ID;
    req[1] = 0x04;          /* Function: Read Input Registers */
    req[2] = 0x31; req[3] = 0x00; /* Start address */
    req[4] = 0x00; req[5] = (uint8_t)count;
    uint16_t crc = crc16(req, 6);
    req[6] = crc & 0xFF;
    req[7] = crc >> 8;

    /* Drive DE high to enable transmit */
    gpio_set_level(PIN_RS485_DE, 1);
    uart_write_bytes(UART_PORT, (const char *)req, sizeof(req));
    uart_wait_tx_done(UART_PORT, pdMS_TO_TICKS(10));
    gpio_set_level(PIN_RS485_DE, 0); /* Switch back to receive */

    /* Expected response: 1+1+1 + count*2 + 2 bytes */
    int expected = 5 + count * 2;
    uint8_t resp[32] = {0};
    int rx = uart_read_bytes(UART_PORT, resp, expected, pdMS_TO_TICKS(100));
    if (rx < expected) {
        return false;
    }

    /* Validate CRC */
    uint16_t rcrc = crc16(resp, rx - 2);
    uint16_t fcrc = resp[rx - 2] | ((uint16_t)resp[rx - 1] << 8);
    if (rcrc != fcrc) {
        return false;
    }

    /* Extract register values (big-endian) */
    for (int i = 0; i < count; i++) {
        regs[i] = ((uint16_t)resp[3 + i * 2] << 8) | resp[4 + i * 2];
    }
    return true;
}

void solar_driver_init(SolarDriver *sd)
{
    sd->pv_voltage = sd->pv_current = sd->pv_power = 0.0f;
    sd->batt_voltage = sd->batt_current = 0.0f;

    /* Configure UART2 for RS485 */
    uart_config_t uart_cfg = {
        .baud_rate  = RS485_BAUDRATE,
        .data_bits  = UART_DATA_8_BITS,
        .parity     = UART_PARITY_DISABLE,
        .stop_bits  = UART_STOP_BITS_1,
        .flow_ctrl  = UART_HW_FLOWCTRL_DISABLE,
    };
    uart_param_config(UART_PORT, &uart_cfg);
    uart_set_pin(UART_PORT, PIN_RS485_TX, PIN_RS485_RX,
                 UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    uart_driver_install(UART_PORT, UART_BUF, 0, 0, NULL, 0);

    /* DE pin: output, default receive mode */
    gpio_config_t de_cfg = {
        .pin_bit_mask = (1ULL << PIN_RS485_DE),
        .mode         = GPIO_MODE_OUTPUT,
        .pull_up_en   = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };
    gpio_config(&de_cfg);
    gpio_set_level(PIN_RS485_DE, 0);

    ESP_LOGI(TAG, "Init OK (UART2 %d bps)", RS485_BAUDRATE);
}

void solar_driver_read(SolarDriver *sd)
{
    uint16_t regs[6] = {0};
    if (!modbus_read_input_regs(regs, 6)) {
        ESP_LOGW(TAG, "Modbus read failed");
        return;
    }
    /* Scale factor: EPEVER sends values * 100 */
    sd->pv_voltage   = regs[0] / 100.0f;
    sd->pv_current   = regs[1] / 100.0f;
    sd->pv_power     = ((uint32_t)regs[3] << 16 | regs[2]) / 100.0f;
    sd->batt_voltage = regs[4] / 100.0f;
    sd->batt_current = regs[5] / 100.0f;
}

float solar_get_pv_power(const SolarDriver *sd)    { return sd->pv_power; }
float solar_get_batt_voltage(const SolarDriver *sd) { return sd->batt_voltage; }

#else /* ENABLE_SOLAR == 0: stub implementations */

void  solar_driver_init(SolarDriver *sd)            { (void)sd; }
void  solar_driver_read(SolarDriver *sd)            { (void)sd; }
float solar_get_pv_power(const SolarDriver *sd)    { (void)sd; return 0.0f; }
float solar_get_batt_voltage(const SolarDriver *sd) { (void)sd; return 0.0f; }

#endif /* ENABLE_SOLAR */
