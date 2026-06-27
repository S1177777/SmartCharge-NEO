#ifndef CONFIG_H
#define CONFIG_H

/* ── ACS712 电流传感器校准 ────────────────────────────────────
 * nRF52840 SAADC 内部参考 0.6V，GAIN_1_6 → 全量程 3.6V
 * 原 ESP32: ADC_VREF=3.3V / ADC_RESOLUTION=4095
 * 此处使用 adc_raw_to_millivolts() 自动换算，不需硬编码 VREF
 */
#define ACS_ZERO_VOLTAGE    1.496f   /* 零电流时输出电压 (V) */
#define ACS_SENSITIVITY     0.122f   /* V/A，针对 3.3V 逻辑 ACS712-05B */
#define ACS_SAMPLE_COUNT    50       /* 采样次数取均值 */
#define ACS_NOISE_FLOOR     0.05f    /* < 0.05A 视为零，消除底噪 */

/* ── 安全阈值 ─────────────────────────────────────────────── */
#define SAFETY_CURRENT_LIMIT  3.0f   /* 超过此值启动风扇 (A) */

/* ── 定时参数 (ms) ───────────────────────────────────────── */
#define HARDWARE_LOOP_MS        20   /* 硬件线程周期，50Hz */
#define TELEMETRY_INTERVAL_MS 5000   /* BLE Notify 遥测间隔 */
#define MODBUS_INTERVAL_MS    2000   /* Modbus 轮询间隔 */
#define DEBOUNCE_DELAY_MS       50   /* 按键去抖延迟 */

/* ── LED PWM 呼吸效果 ─────────────────────────────────────── */
#define LED_PWM_PERIOD_NS  20000000U /* 20ms 周期 = 50Hz */
#define LED_BREATHE_STEP         5   /* 每次步进亮度（0-255） */

/* ── RS485 / Modbus ──────────────────────────────────────── */
#define MODBUS_SLAVE_ID    1
#define RS485_BAUDRATE     115200

/* ── 功能开关 ────────────────────────────────────────────── */
#define ENABLE_RELAYS   1
#define ENABLE_SENSORS  1
#define ENABLE_BUTTON   1
#define ENABLE_LED      1
#define ENABLE_SOLAR    0   /* 设为 1 启用 EPEVER Modbus 太阳能控制器 */
#define ENABLE_BLE      1

#endif /* CONFIG_H */
