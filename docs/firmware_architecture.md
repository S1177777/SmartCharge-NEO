# SmartCharge NEO — 固件架构报告

> 索邦大学工程课程项目  
> 作者：Ren Yulin · Amine · Nicolas

---

## 目录

1. [项目概述](#1-项目概述)
2. [仓库分支结构](#2-仓库分支结构)
3. [固件版本对比](#3-固件版本对比)
4. [版本一：Arduino 原型（main）](#4-版本一arduino-原型main)
5. [版本二：ESP-IDF 纯 C（RTOSbranch）](#5-版本二esp-idf-纯-crtOSbranch)
6. [版本三：Zephyr RTOS + BLE（nrf52840dk）](#6-版本三zephyr-rtos--blenrf52840dk)
7. [FreeRTOS 优化详解](#7-freertos-优化详解)
8. [BLE GATT 服务设计](#8-ble-gatt-服务设计)
9. [硬件引脚映射](#9-硬件引脚映射)
10. [构建与烧录](#10-构建与烧录)

---

## 1. 项目概述

SmartCharge NEO 是一个智能电动汽车充电桩管理系统，由 IoT 固件与 Web 应用共同构成。固件负责控制充电硬件并上报传感器数据，Web 应用提供实时地图与预约管理。

**系统核心功能：**
- 继电器控制充电通断
- ACS712 电流传感器实时检测（50 次采样均值，噪声消除）
- 按键 + LED 本地操作界面（按键去抖，呼吸效果）
- EPEVER 太阳能控制器数据读取（RS485 Modbus RTU）
- 远程通信：WiFi HTTP 遥测 + MQTT 命令（或 BLE GATT）

---

## 2. 仓库分支结构

```
SmartCharge-NEO (GitHub: S1177777/SmartCharge-NEO)
│
├── main                    原型验证（Arduino .ino）
├── RTOSbranch              生产版本（ESP-IDF 纯 C + FreeRTOS 优化）
├── nrf52840dk              硬件迁移版本（nRF52840-DK + Zephyr + BLE）
├── demo                    演示分支
└── feature/web_dev_Yulin   Web 前后端开发
```

| 分支 | 目标平台 | 通信方式 | 语言/框架 | 定位 |
|------|---------|---------|----------|------|
| `main` | ESP32 DevKit V1 | WiFi + MQTT | Arduino C++ | 快速原型 |
| `RTOSbranch` | ESP32 DevKit V1 | WiFi + MQTT | ESP-IDF 纯 C | 生产代码 |
| `nrf52840dk` | nRF52840-DK | BLE GATT | Zephyr C | 硬件迁移 |

---

## 3. 固件版本对比

```
                ┌──────────────────────────────────────────────────┐
                │               固件演进路径                        │
                │                                                  │
                │  main (Arduino)                                  │
                │       │                                          │
                │       │ 重构：去除 Arduino 框架，采用原生 RTOS    │
                │       ▼                                          │
                │  RTOSbranch (ESP-IDF)                           │
                │       │                                          │
                │       │ 迁移：更换硬件平台，WiFi → BLE           │
                │       ▼                                          │
                │  nrf52840dk (Zephyr)                            │
                └──────────────────────────────────────────────────┘
```

---

## 4. 版本一：Arduino 原型（main）

**位置：** `firmware/SmartCharge/`

### 4.1 文件结构

```
firmware/SmartCharge/
├── SmartCharge.ino     主入口（setup + FreeRTOS 双核任务）
├── Config.h            引脚定义与配置常量
├── Drivers.h           硬件驱动层（5 个 C++ 类）
├── Managers.h          业务逻辑层（3 个 C++ 类）
├── Services.h          HTTP REST 服务（IoTService）
└── MQTTService.h       MQTT 服务（MQTTService）
```

### 4.2 分层架构

```
┌──────────────────────────────────────┐
│          SmartCharge.ino             │
│  全局对象实例化 + FreeRTOS 任务创建    │
└──────────────────────────────────────┘
                    │
        ┌───────────┴───────────┐
        ▼                       ▼
┌──────────────┐       ┌──────────────────┐
│  TaskHardware │       │  TaskNetwork      │
│  Core 1, 20ms │       │  Core 0, 5000ms   │
└──────┬───────┘       └────────┬─────────┘
       │                        │
       ▼                        ▼
┌─────────────────┐   ┌──────────────────────┐
│   Managers 层    │   │      Services 层       │
│ PowerManager     │   │ IoTService (HTTP)      │
│ InterfaceManager │   │ MQTTService (MQTT)     │
│ SolarManager     │   └──────────────────────┘
└────────┬────────┘
         │
         ▼
┌─────────────────┐
│   Drivers 层     │
│ RelayDriver      │
│ ButtonDriver     │
│ LedDriver        │
│ CurrentSensor    │
│ SolarDriver      │
└─────────────────┘
```

### 4.3 主要问题

| 问题 | 描述 |
|------|------|
| Arduino 抽象层 | `analogRead`、`digitalWrite` 隐藏底层细节，不可移植 |
| 依赖第三方库 | `PubSubClient`、`ArduinoJson`、`ModbusMaster` |
| C++ 类 | Zephyr/ESP-IDF 主要使用 C |
| 任务通信 | `portMUX_TYPE` + `volatile bool`，竞争风险 |
| 网络任务 | `vTaskDelay(5000ms)` 死等，响应延迟高 |

---

## 5. 版本二：ESP-IDF 纯 C（RTOSbranch）

**位置：** `firmware/SmartCharge-ESPIDF/`

### 5.1 文件结构

```
firmware/SmartCharge-ESPIDF/
├── CMakeLists.txt              顶层构建入口
├── sdkconfig.defaults          预配置 Kconfig
└── main/
    ├── CMakeLists.txt          组件注册（idf_component_register）
    ├── config.h                全局常量（引脚/WiFi/MQTT/阈值）
    ├── main.c                  app_main + 双核任务 + FreeRTOS 原语创建
    ├── drivers/
    │   ├── relay_driver.h/.c   GPIO 输出（gpio_set_level）
    │   ├── button_driver.h/.c  GPIO 中断 + Task Notification
    │   ├── led_driver.h/.c     LEDC PWM 呼吸效果
    │   ├── current_sensor.h/.c ADC Oneshot + 校准
    │   └── solar_driver.h/.c   UART2 + 手写 Modbus RTU CRC16
    ├── managers/
    │   ├── power_manager.h/.c  继电器控制 + Queue 命令接收
    │   ├── interface_manager.h/.c LED 状态反馈
    │   └── solar_manager.h/.c  SW Timer + 信号量触发 Modbus 轮询
    └── services/
        ├── iot_service.h/.c    esp_wifi + esp_http_client + cJSON
        └── mqtt_service.h/.c   esp_mqtt_client（LWT 配置）
```

### 5.2 Arduino → ESP-IDF API 映射

| 功能 | Arduino API | ESP-IDF API |
|------|------------|-------------|
| GPIO 输出 | `digitalWrite(pin, val)` | `gpio_set_level(pin, val)` |
| GPIO 输入上拉 | `pinMode(INPUT_PULLUP)` | `gpio_config()` + `GPIO_PULLUP_ENABLE` |
| GPIO 中断 | `attachInterrupt()` | `gpio_isr_handler_add()` |
| ADC 读取 | `analogRead(pin)` | `adc_oneshot_read()` |
| PWM 初始化 | `ledcSetup()` + `ledcAttachPin()` | `ledc_timer_config()` + `ledc_channel_config()` |
| PWM 写值 | `ledcWrite(ch, duty)` | `ledc_set_duty()` + `ledc_update_duty()` |
| UART 初始化 | `Serial2.begin(115200)` | `uart_driver_install()` + `uart_param_config()` |
| WiFi 连接 | `WiFi.begin(ssid, pass)` | `esp_wifi_start()` + 事件回调 |
| HTTP POST | `HTTPClient::POST()` | `esp_http_client_perform()` |
| MQTT 客户端 | `PubSubClient` | `esp_mqtt_client` |
| JSON 构建 | `ArduinoJson` | `cJSON`（ESP-IDF 内置） |
| FreeRTOS 任务 | `xTaskCreatePinnedToCore()` | 完全相同（原生支持） |
| 日志输出 | `Serial.println()` | `ESP_LOGI(TAG, ...)` |

### 5.3 任务架构

```
app_main (Core 0, 一次性)
    │
    ├── relay 自检（ON 2s → OFF）
    │
    ├── xTaskCreatePinnedToCore → task_hardware (Core 1, Pri 2)
    │       │
    │       │   xTaskNotifyWait(timeout=20ms)
    │       │       ├── 超时到期：正常 50Hz 硬件更新
    │       │       └── BUTTON_NOTIF_BIT：立即处理按键（去抖后 toggle）
    │       │
    │       ├── power_manager_update()   ← xQueueReceive 命令队列
    │       ├── interface_manager_update() ← LED 反馈
    │       └── solar_manager_update()  ← xSemaphoreTake(0) 非阻塞
    │
    └── xTaskCreatePinnedToCore → task_network (Core 0, Pri 1)
            │
            │   xTimerCreate("telemetry", 5000ms) → xSemaphoreGive
            │   xSemaphoreTake(portMAX_DELAY)     ← 不占 CPU
            │
            ├── iot_service_update()    HTTP POST 遥测 + 解析命令
            │       └── power_manager_set_charging() → xQueueSend
            └── mqtt_service_update()  MQTT 发布 JSON 状态
                    └── MQTT_EVENT_DATA → power_manager_set_charging() → xQueueSend
```

---

## 6. 版本三：Zephyr RTOS + BLE（nrf52840dk）

**位置：** `firmware/SmartCharge-Zephyr/`

### 6.1 文件结构

```
firmware/SmartCharge-Zephyr/
├── CMakeLists.txt
├── prj.conf                    Kconfig（BLE + GPIO + ADC + PWM + UART）
├── boards/
│   └── nrf52840dk_nrf52840.overlay   DeviceTree 引脚映射
└── src/
    ├── config.h
    ├── main.c                  K_THREAD_DEFINE + ble_service_init
    ├── drivers/                Zephyr API（gpio_dt_spec / pwm_dt_spec / adc_dt_spec）
    ├── managers/               业务逻辑（atomic_t 线程安全）
    └── services/
        └── ble_service.h/.c    BLE GATT Server（替代 WiFi + MQTT）
```

### 6.2 ESP32 → nRF52840-DK 平台迁移

| 层 | ESP32 Arduino | nRF52840-DK Zephyr |
|----|--------------|-------------------|
| 构建系统 | Arduino IDE | `west build` (CMake) |
| RTOS | FreeRTOS | Zephyr Kernel |
| 任务创建 | `xTaskCreatePinnedToCore()` | `K_THREAD_DEFINE()` |
| 定时器 | `xTimerCreate()` | `k_work_delayable` |
| GPIO | `gpio_set_level()` | `gpio_pin_set_dt()` |
| PWM | `ledc_set_duty()` | `pwm_set_dt()` |
| ADC | `adc_oneshot_read()` | `adc_read()` + `adc_raw_to_millivolts_dt()` |
| UART | `uart_driver_install()` | `uart_driver_install()` (Zephyr 版) |
| 网络 | WiFi + MQTT | **BLE GATT Server** |
| 引脚定义 | `#define PIN_x GPIO_NUM_x` | DeviceTree Overlay |

### 6.3 BLE 替代 MQTT 的功能映射

| 原 MQTT/HTTP 功能 | BLE GATT 替代方案 |
|------------------|-----------------|
| `MQTT Publish state`（5s） | Telemetry Characteristic **Notify** |
| `MQTT Subscribe set`（ON/OFF） | Command Characteristic **Write** |
| `MQTT Last Will`（online/offline） | `bt_conn_cb.disconnected` 回调 |
| `HTTP POST`（遥测+命令） | BLE Notify + Write 双向通道 |

---

## 7. FreeRTOS 优化详解

> 适用于 `RTOSbranch`（ESP-IDF 版）

### 7.1 命令传递：Queue 替代 portMUX

**优化前（共享内存 + 自旋锁）：**
```c
// 写端（网络任务）：
taskENTER_CRITICAL(&pm->mux);
pm->charging_requested = true;
taskEXIT_CRITICAL(&pm->mux);

// 读端（硬件任务）：
taskENTER_CRITICAL(&pm->mux);
bool state = pm->charging_requested;
taskEXIT_CRITICAL(&pm->mux);
```
- 问题：关中断实现的自旋锁在多核 ESP32 上会短暂阻塞两个核心
- 问题：共享状态导致两个任务存在隐式耦合

**优化后（FreeRTOS Queue）：**
```c
// 写端（网络任务/MQTT 回调）— 任意上下文安全调用：
uint8_t cmd = 1;
xQueueSend(pm->cmd_queue, &cmd, 0);   // 非阻塞，无需关中断

// 读端（硬件任务）— 独占 charging_active，无需锁：
uint8_t cmd;
while (xQueueReceive(pm->cmd_queue, &cmd, 0) == pdTRUE) {
    pm->charging_active = (cmd != 0);
}
```
- `charging_active` 由硬件任务独占写入，完全消除竞争
- Queue 由 FreeRTOS 内部保证线程安全，无需手动加锁

### 7.2 按键响应：Task Notification 替代 Flag 轮询

**优化前（ISR → flag → 20ms 轮询）：**
```
按键按下 → ISR 设 b->pending=true → 最坏等 20ms → hardware_task 发现 flag
```

**优化后（ISR → xTaskNotifyFromISR → 立即唤醒）：**
```c
// ISR 中：
xTaskNotifyFromISR(b->hw_task, BUTTON_NOTIF_BIT, eSetBits, &higher_prio_woken);
portYIELD_FROM_ISR(higher_prio_woken);

// 硬件任务：
xTaskNotifyWait(0, ULONG_MAX, &notif_val, pdMS_TO_TICKS(20));
//              ↑ 有通知立即返回，无通知 20ms 后返回（维持 50Hz）
if (notif_val & BUTTON_NOTIF_BIT) {
    /* 去抖验证后 toggle */
}
```
- 按键响应延迟：从最坏 **20ms** 降至 **< 1ms**
- 硬件任务同时兼顾事件驱动（按键）和定时轮询（50Hz），一个 `xTaskNotifyWait` 完成

### 7.3 网络定时：Software Timer + 信号量替代 vTaskDelay

**优化前（阻塞 5s）：**
```c
while (1) {
    do_telemetry();
    vTaskDelay(pdMS_TO_TICKS(5000));  // 5s 内任务完全阻塞，无法处理其他事件
}
```

**优化后（SW Timer 触发，任务事件驱动）：**
```c
// 定时器回调（在 FreeRTOS Timer Task 上下文执行）：
static void net_timer_cb(TimerHandle_t t) {
    xSemaphoreGive(s_net_sem);         // 非阻塞，唤醒网络任务
}

// 网络任务：
xSemaphoreTake(s_net_sem, portMAX_DELAY);  // 等待信号量，0 CPU 占用
do_telemetry();                             // 执行工作
```
- 网络任务等待期间 CPU 占用为 0（Idle 任务可执行省电操作）
- 后续可扩展：加入第二个通知位实现即时命令响应，无需更改任务结构

### 7.4 Modbus 轮询：Software Timer + 信号量替代时间戳比较

**优化前（每 20ms 比较时间戳）：**
```c
int64_t now_ms = esp_timer_get_time() / 1000;
if ((now_ms - sm->last_read_ms) >= 2000) {   // 每次都要读系统时钟
    solar_driver_read(sm->driver);
    sm->last_read_ms = now_ms;
}
```

**优化后（SW Timer 精确触发）：**
```c
// 初始化：创建 2s 自动重载定时器
sm->timer = xTimerCreate("modbus", pdMS_TO_TICKS(2000), pdTRUE, sm, solar_timer_cb);

// update()（每 20ms 调用，非阻塞）：
if (xSemaphoreTake(sm->timer_sem, 0) == pdTRUE) {
    solar_driver_read(sm->driver);   // 只在定时器触发时执行
}
```
- 定时器由 FreeRTOS 内核精确管理，误差 < 1 个 tick
- `solar_manager_update()` 在大多数调用中仅执行一次 `xSemaphoreTake` 判断

### 7.5 优化效果对比总结

| 指标 | 优化前 | 优化后 |
|------|--------|--------|
| 按键响应延迟 | 最坏 20ms（轮询） | < 1ms（事件驱动） |
| 命令传递安全性 | 自旋锁（短暂关中断） | Queue（内核保证，无锁） |
| 网络任务等待 CPU | 高（vTaskDelay 仍占调度） | 0（信号量阻塞，Idle 可运行） |
| Modbus 定时精度 | 受系统调度抖动影响 | FreeRTOS 定时器内核级精度 |
| 代码耦合度 | 高（共享内存） | 低（Queue 解耦） |

---

## 8. BLE GATT 服务设计

> 适用于 `nrf52840dk`（Zephyr 版）

### 8.1 自定义 UUID

```
Service:           12345678-0000-1000-8000-00805f9b34fb
Telemetry (Ntf):   12345678-0001-1000-8000-00805f9b34fb
Command   (Wrt):   12345678-0002-1000-8000-00805f9b34fb
Availability (Ntf):12345678-0003-1000-8000-00805f9b34fb
```

### 8.2 特征值定义

| 特征值 | 属性 | 负载 | 功能 |
|--------|------|------|------|
| **Telemetry** | Read + Notify | JSON（最大 128B） | 每 5s 推送传感器数据 |
| **Command** | Write + WriteNoResp | `"ON"` / `"OFF"` | 控制继电器开关 |
| **Availability** | Read + Notify | `"online"` / `"offline"` | 连接状态（替代 MQTT LWT） |

### 8.3 Telemetry JSON 格式

```json
{
  "v":  12.30,       // voltage (V)
  "i":  1.500,       // current (A)
  "p":  0.018,       // power (kW)
  "pv": 50.0,        // PV power (W)
  "bv": 12.10,       // battery voltage (V)
  "r":  "ON",        // relay state
  "s":  "CHARGING"   // status: AVAILABLE / CHARGING / FAULT
}
```

### 8.4 连接生命周期

```
BLE 设备上电
    │
    ├── bt_le_adv_start() → 广播 "SmartCharge-NEO"
    │
    │   手机/网关扫描并连接
    │
    ├── on_connected()
    │   ├── Availability Notify → "online"
    │   └── k_work_reschedule(&telemetry_work, 500ms)  开始推送
    │
    │   5s 间隔持续 Notify Telemetry
    │
    └── on_disconnected()
        ├── Availability 本地标记 "offline"
        ├── 停止 Telemetry 推送
        └── bt_le_adv_start()  重新广播，等待下一次连接
```

---

## 9. 硬件引脚映射

### 9.1 ESP32 DevKit V1（main / RTOSbranch）

| 功能 | GPIO | 说明 |
|------|------|------|
| 主继电器 | GPIO 25 | Active HIGH |
| 风扇继电器 | GPIO 26 | Active HIGH |
| 按键输入 | GPIO 27 | 内部上拉，低电平触发 |
| 状态 LED | GPIO 14 | PWM（LEDC CH0，50Hz，8-bit） |
| ACS712 ADC | GPIO 35 | ADC1_CH7，12dB 衰减 |
| RS485 DE | GPIO 4 | Active HIGH（发送使能） |
| RS485 RX | GPIO 16 | UART2 |
| RS485 TX | GPIO 17 | UART2，115200 bps |

### 9.2 nRF52840-DK（nrf52840dk）

| 功能 | ESP32 GPIO | nRF52840 引脚 | 说明 |
|------|-----------|--------------|------|
| 主继电器 | GPIO 25 | P0.13 (LED1) | 调试借用板载 LED |
| 风扇继电器 | GPIO 26 | P0.14 (LED2) | Active HIGH |
| 按键输入 | GPIO 27 | P0.11 (Button1) | Active LOW，内部上拉 |
| 状态 LED | GPIO 14 | P0.13 / PWM0 CH0 | 呼吸效果 |
| ACS712 ADC | GPIO 35 | P0.02 (AIN0) | SAADC，GAIN_1/6 |
| RS485 DE | GPIO 4 | P0.07 | GPIO Active HIGH |
| RS485 RX | GPIO 16 | P0.06 (UART1 RX) | |
| RS485 TX | GPIO 17 | P0.08 (UART1 TX) | 115200 bps |

> **注意：** nRF52840-DK 上 P0.13 在调试阶段同时用作继电器 GPIO 和 PWM LED，生产环境需分配独立引脚。

---

## 10. 构建与烧录

### 10.1 版本一：Arduino（main）

1. 安装 Arduino IDE 并添加 ESP32 开发板支持
2. 安装依赖库：`PubSubClient`、`ArduinoJson`、`ModbusMaster`
3. 打开 `firmware/SmartCharge/SmartCharge.ino`
4. 选择开发板 `ESP32 Dev Module`，上传

### 10.2 版本二：ESP-IDF（RTOSbranch）

```bash
# 安装 ESP-IDF v5.x 并激活环境
. $IDF_PATH/export.sh

# 编译
cd firmware/SmartCharge-ESPIDF
idf.py build

# 烧录并监控串口
idf.py -p /dev/ttyUSB0 flash monitor
```

**期望串口输出：**
```
I (xxx) main: --- SmartCharge NEO Booting (ESP-IDF) ---
I (xxx) relay_driver: Init OK (pin 25)
I (xxx) main: Self-Test: Main Relay ON (2s)...
I (xxx) main: Self-Test: Main Relay OFF
I (xxx) iot_svc: WiFi connected! IP: 172.20.10.x
I (xxx) mqtt_svc: MQTT connected, subscribed to smartcharge/station1/set
I (xxx) main: System started (FreeRTOS: queue + SW timers + task notify)
```

### 10.3 版本三：Zephyr（nrf52840dk）

```bash
# 安装 nRF Connect SDK（推荐通过 nRF Connect for Desktop）
# 初始化 west workspace

# 编译
west build -b nrf52840dk/nrf52840 firmware/SmartCharge-Zephyr

# 烧录
west flash

# 串口监控
west espressif monitor   # 或使用 minicom / PuTTY
```

**BLE 功能验证（使用 nRF Connect for Mobile）：**
1. 扫描找到 `SmartCharge-NEO`
2. 连接后订阅 Telemetry Characteristic
3. 每 5s 收到 JSON 数据
4. 向 Command Characteristic 写入 `ON` / `OFF` 控制继电器

---

## 附录：技术选型说明

| 选择 | 原因 |
|------|------|
| ESP-IDF 而非 Arduino | 直接使用 FreeRTOS 原语，可移植性强，面试技术含量更高 |
| cJSON 而非 ArduinoJson | ESP-IDF 内置组件，无需额外依赖 |
| Queue 而非 Mutex | 解耦任务，Queue 本身即通信机制，无需手动管理锁 |
| Task Notification 而非 Semaphore | 更轻量（无需额外内核对象），适合单一 ISR → 单一任务场景 |
| Software Timer 而非 vTaskDelay | 定时精度更高，任务可同时等待多个事件 |
| BLE GATT 而非 WiFi | 无需路由器基础设施，手机直连，适合户外充电桩部署 |
| Zephyr DeviceTree | 硬件配置与代码分离，板级适配无需修改 C 源码 |
