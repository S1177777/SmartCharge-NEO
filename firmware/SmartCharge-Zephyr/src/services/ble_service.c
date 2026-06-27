#include "ble_service.h"
#include "config.h"
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <string.h>
#include <stdio.h>

LOG_MODULE_REGISTER(ble_service, LOG_LEVEL_INF);

/* ── UUID 定义 ───────────────────────────────────────────────
 * SmartCharge NEO 自定义 128-bit UUID
 *   Service:          12345678-0000-1000-8000-00805f9b34fb
 *   Telemetry (Ntf):  12345678-0001-1000-8000-00805f9b34fb
 *   Command   (Wrt):  12345678-0002-1000-8000-00805f9b34fb
 *   Availability(Ntf):12345678-0003-1000-8000-00805f9b34fb
 */
#define BT_UUID_SC_SERVICE \
	BT_UUID_DECLARE_128(BT_UUID_128_ENCODE(0x12345678, 0x0000, 0x1000, 0x8000, 0x00805f9b34fbULL))

#define BT_UUID_SC_TELEMETRY \
	BT_UUID_DECLARE_128(BT_UUID_128_ENCODE(0x12345678, 0x0001, 0x1000, 0x8000, 0x00805f9b34fbULL))

#define BT_UUID_SC_COMMAND \
	BT_UUID_DECLARE_128(BT_UUID_128_ENCODE(0x12345678, 0x0002, 0x1000, 0x8000, 0x00805f9b34fbULL))

#define BT_UUID_SC_AVAILABILITY \
	BT_UUID_DECLARE_128(BT_UUID_128_ENCODE(0x12345678, 0x0003, 0x1000, 0x8000, 0x00805f9b34fbULL))

/* ── 内部状态 ────────────────────────────────────────────── */
static PowerManager *g_pm;
static SolarManager *g_sm;
static struct bt_conn *g_conn;

/* 遥测缓冲区（JSON，最大 128 字节） */
static char telemetry_buf[128];
static char avail_buf[8];         /* "online" / "offline" */

/* CCC 状态（是否订阅 Notify） */
static bool telemetry_notify_enabled;
static bool avail_notify_enabled;

/* ── 遥测定时发送（k_work_delayable） ───────────────────── */
static struct k_work_delayable telemetry_work;

static void build_telemetry(void)
{
	float current   = power_manager_get_current(g_pm);
	const char *sts = power_manager_get_status(g_pm);
	float pv_power  = solar_manager_get_pv_power(g_sm);
	float batt_v    = solar_manager_get_batt_voltage(g_sm);
	float voltage   = batt_v * 10.0f;  /* EPEVER 寄存器值 * 0.1 = 实际V，*10 还原 */
	float power_kw  = (voltage * current) / 1000.0f;
	const char *relay_str = (strcmp(sts, "CHARGING") == 0) ? "ON" : "OFF";

	snprintf(telemetry_buf, sizeof(telemetry_buf),
		 "{\"v\":%.2f,\"i\":%.3f,\"p\":%.3f,"
		 "\"pv\":%.1f,\"bv\":%.2f,\"r\":\"%s\",\"s\":\"%s\"}",
		 voltage, current, power_kw, pv_power, batt_v, relay_str, sts);
}

static void telemetry_work_handler(struct k_work *work)
{
	if (!g_conn || !telemetry_notify_enabled) {
		goto reschedule;
	}

	build_telemetry();

	/* 发送 Telemetry Notify */
	struct bt_gatt_notify_params params = {
		.attr = &smartcharge_svc.attrs[1], /* Telemetry characteristic value attr */
		.data = telemetry_buf,
		.len  = strlen(telemetry_buf),
	};
	int err = bt_gatt_notify_cb(g_conn, &params);
	if (err) {
		LOG_WRN("Telemetry notify err: %d", err);
	} else {
		LOG_DBG("Telemetry: %s", telemetry_buf);
	}

reschedule:
	k_work_reschedule(&telemetry_work, K_MSEC(TELEMETRY_INTERVAL_MS));
}

/* ── GATT 回调 ───────────────────────────────────────────── */

static ssize_t telemetry_read_cb(struct bt_conn *conn,
				 const struct bt_gatt_attr *attr,
				 void *buf, uint16_t len, uint16_t offset)
{
	build_telemetry();
	return bt_gatt_attr_read(conn, attr, buf, len, offset,
				 telemetry_buf, strlen(telemetry_buf));
}

static void telemetry_ccc_changed(const struct bt_gatt_attr *attr, uint16_t value)
{
	telemetry_notify_enabled = (value == BT_GATT_CCC_NOTIFY);
	LOG_INF("Telemetry notify %s", telemetry_notify_enabled ? "ON" : "OFF");
}

static ssize_t command_write_cb(struct bt_conn *conn,
				const struct bt_gatt_attr *attr,
				const void *buf, uint16_t len,
				uint16_t offset, uint8_t flags)
{
	const char *cmd = (const char *)buf;
	LOG_INF("BLE Command: %.*s", len, cmd);

	if (len >= 2 && strncmp(cmd, "ON", 2) == 0) {
		power_manager_set_charging(g_pm, true);
	} else if (len >= 3 && strncmp(cmd, "OFF", 3) == 0) {
		power_manager_set_charging(g_pm, false);
	} else {
		LOG_WRN("Unknown BLE command");
	}
	return len;
}

static ssize_t avail_read_cb(struct bt_conn *conn,
			     const struct bt_gatt_attr *attr,
			     void *buf, uint16_t len, uint16_t offset)
{
	return bt_gatt_attr_read(conn, attr, buf, len, offset,
				 avail_buf, strlen(avail_buf));
}

static void avail_ccc_changed(const struct bt_gatt_attr *attr, uint16_t value)
{
	avail_notify_enabled = (value == BT_GATT_CCC_NOTIFY);
	LOG_INF("Availability notify %s", avail_notify_enabled ? "ON" : "OFF");
}

/* ── GATT 服务定义 ───────────────────────────────────────── */
BT_GATT_SERVICE_DEFINE(smartcharge_svc,
	BT_GATT_PRIMARY_SERVICE(BT_UUID_SC_SERVICE),

	/* Telemetry: Read + Notify */
	BT_GATT_CHARACTERISTIC(BT_UUID_SC_TELEMETRY,
		BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY,
		BT_GATT_PERM_READ,
		telemetry_read_cb, NULL, telemetry_buf),
	BT_GATT_CCC(telemetry_ccc_changed,
		BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),

	/* Command: Write（接收 "ON" / "OFF"） */
	BT_GATT_CHARACTERISTIC(BT_UUID_SC_COMMAND,
		BT_GATT_CHRC_WRITE | BT_GATT_CHRC_WRITE_WITHOUT_RESP,
		BT_GATT_PERM_WRITE,
		NULL, command_write_cb, NULL),

	/* Availability: Read + Notify（替代 MQTT LWT） */
	BT_GATT_CHARACTERISTIC(BT_UUID_SC_AVAILABILITY,
		BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY,
		BT_GATT_PERM_READ,
		avail_read_cb, NULL, avail_buf),
	BT_GATT_CCC(avail_ccc_changed,
		BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
);

/* ── 广播数据 ────────────────────────────────────────────── */
static const struct bt_data ad[] = {
	BT_DATA_BYTES(BT_DATA_FLAGS, BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR),
	BT_DATA_BYTES(BT_DATA_UUID128_ALL,
		0xfb, 0x34, 0x9b, 0x5f, 0x80, 0x00,
		0x00, 0x80, 0x00, 0x10, 0x00, 0x00,
		0x78, 0x56, 0x34, 0x12),
};

static const struct bt_data sd[] = {
	BT_DATA(BT_DATA_NAME_COMPLETE,
		CONFIG_BT_DEVICE_NAME, sizeof(CONFIG_BT_DEVICE_NAME) - 1),
};

/* ── 连接生命周期回调（替代 MQTT LWT） ───────────────────── */
static void notify_availability(const char *status)
{
	strncpy(avail_buf, status, sizeof(avail_buf) - 1);
	avail_buf[sizeof(avail_buf) - 1] = '\0';

	if (g_conn && avail_notify_enabled) {
		bt_gatt_notify(g_conn, &smartcharge_svc.attrs[8],
			       avail_buf, strlen(avail_buf));
	}
}

static void on_connected(struct bt_conn *conn, uint8_t err)
{
	if (err) {
		LOG_ERR("BLE connect failed: %d", err);
		return;
	}
	g_conn = bt_conn_ref(conn);
	LOG_INF("BLE connected");
	notify_availability("online");

	/* 立即开始遥测发送 */
	k_work_reschedule(&telemetry_work, K_MSEC(500));
}

static void on_disconnected(struct bt_conn *conn, uint8_t reason)
{
	LOG_INF("BLE disconnected (reason: 0x%02x)", reason);
	notify_availability("offline");

	if (g_conn) {
		bt_conn_unref(g_conn);
		g_conn = NULL;
	}
	telemetry_notify_enabled = false;
	avail_notify_enabled = false;

	/* 断开后重新广播 */
	int err = bt_le_adv_start(BT_LE_ADV_CONN, ad, ARRAY_SIZE(ad),
				  sd, ARRAY_SIZE(sd));
	if (err) {
		LOG_ERR("Re-advertising failed: %d", err);
	}
}

BT_CONN_CB_DEFINE(conn_callbacks) = {
	.connected    = on_connected,
	.disconnected = on_disconnected,
};

/* ── 公共初始化 ──────────────────────────────────────────── */
void ble_service_init(PowerManager *pm, SolarManager *sm)
{
	g_pm = pm;
	g_sm = sm;
	g_conn = NULL;
	telemetry_notify_enabled = false;
	avail_notify_enabled = false;

	strncpy(avail_buf, "offline", sizeof(avail_buf));

	k_work_init_delayable(&telemetry_work, telemetry_work_handler);

	int err = bt_enable(NULL);
	if (err) {
		LOG_ERR("bt_enable failed: %d", err);
		return;
	}

	err = bt_le_adv_start(BT_LE_ADV_CONN, ad, ARRAY_SIZE(ad),
			      sd, ARRAY_SIZE(sd));
	if (err) {
		LOG_ERR("Advertising failed: %d", err);
		return;
	}

	LOG_INF("BLE advertising as \"%s\"", CONFIG_BT_DEVICE_NAME);
}
