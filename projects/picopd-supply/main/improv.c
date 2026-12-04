// SPDX-License-Identifier: MIT
// Improv Wi-Fi provisioning over the USB serial port and Bluetooth LE. Protocol: https://www.improv-wifi.com
#include "improv.h"

#include <string.h>
#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "net.h"
#include "sdkconfig.h"
#include "settings.h"

#if CONFIG_SUPPLY_IMPROV_BLE
#include "esp_timer.h"
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"
#endif

static const char *TAG = "improv";

// ---------- protocol ----------

enum { ST_AUTHORIZED = 0x02, ST_PROVISIONING = 0x03, ST_PROVISIONED = 0x04 };
enum { ERR_NONE = 0x00, ERR_INVALID_RPC = 0x01, ERR_UNKNOWN_RPC = 0x02, ERR_CANT_CONNECT = 0x03, ERR_UNKNOWN = 0xFF };
enum { CMD_WIFI = 0x01, CMD_STATE = 0x02, CMD_INFO = 0x03 };

static uint8_t current_state(void)
{
    return net_mode() == NET_STATION ? ST_PROVISIONED : ST_AUTHORIZED;
}

// Builds an RPC result body: cmd, total length, then each string as length + bytes. Returns its size.
static size_t build_result(uint8_t cmd, const char *const *strs, int n, uint8_t *out, size_t cap)
{
    size_t o = 2;
    for (int i = 0; i < n; i++) {
        size_t l = strlen(strs[i]);
        if (o + 1 + l > cap) break;
        out[o++] = (uint8_t)l;
        memcpy(out + o, strs[i], l);
        o += l;
    }
    out[0] = cmd;
    out[1] = (uint8_t)(o - 2);
    return o;
}

static size_t result_url(uint8_t cmd, uint8_t *out, size_t cap)
{
    char url[64];
    snprintf(url, sizeof(url), "http://%s/%s", net_ip(), "");
    const char *s[] = {url};
    return build_result(cmd, s, 1, out, cap);
}

static size_t result_info(uint8_t *out, size_t cap)
{
    const esp_app_desc_t *app = esp_app_get_description();
    const char *s[] = {app->project_name, app->version, "ESP32-C3", net_device_name()};
    return build_result(CMD_INFO, s, 4, out, cap);
}

// Parses "send Wi-Fi settings" data: ssid_len, ssid, pass_len, pass.
static bool parse_wifi(const uint8_t *d, size_t len, char *ssid, char *pass)
{
    if (len < 2 || d[0] > SETTINGS_SSID_MAX || 1u + d[0] + 1u > len) return false;
    size_t sl = d[0], pl = d[1 + sl];
    if (pl > SETTINGS_PASS_MAX || 2u + sl + pl > len) return false;
    memcpy(ssid, d + 1, sl);
    ssid[sl] = '\0';
    memcpy(pass, d + 2 + sl, pl);
    pass[pl] = '\0';
    return true;
}

// ---------- serial transport (USB Serial/JTAG) ----------
// Packet: "IMPROV" version=1 type len data... checksum(sum of all previous bytes). Log lines on the same port are
// ignored by Improv clients, which look for the header.

enum { PK_STATE = 0x01, PK_ERROR = 0x02, PK_RPC = 0x03, PK_RESULT = 0x04 };

static void serial_send(uint8_t type, const uint8_t *data, size_t len)
{
    uint8_t pk[9 + 128 + 1];
    if (len > 128) return;
    memcpy(pk, "IMPROV", 6);
    pk[6] = 1;
    pk[7] = type;
    pk[8] = (uint8_t)len;
    memcpy(pk + 9, data, len);
    uint8_t sum = 0;
    for (size_t i = 0; i < 9 + len; i++) sum += pk[i];
    pk[9 + len] = sum;
    pk[10 + len] = '\n';
    usb_serial_jtag_write_bytes(pk, 11 + len, pdMS_TO_TICKS(50));
}

static void serial_byte(uint8_t b, uint8_t st)
{
    serial_send(st, &b, 1);
}

static void serial_handle_rpc(const uint8_t *d, size_t len)
{
    uint8_t out[128];
    if (len < 2 || 2u + d[1] > len) {
        serial_byte(ERR_INVALID_RPC, PK_ERROR);
        return;
    }
    switch (d[0]) {
    case CMD_STATE:
        serial_byte(current_state(), PK_STATE);
        if (current_state() == ST_PROVISIONED) serial_send(PK_RESULT, out, result_url(CMD_STATE, out, sizeof(out)));
        break;
    case CMD_INFO:
        serial_send(PK_RESULT, out, result_info(out, sizeof(out)));
        break;
    case CMD_WIFI: {
        char ssid[SETTINGS_SSID_MAX + 1], pass[SETTINGS_PASS_MAX + 1];
        if (!parse_wifi(d + 2, d[1], ssid, pass)) {
            serial_byte(ERR_INVALID_RPC, PK_ERROR);
            break;
        }
        serial_byte(ST_PROVISIONING, PK_STATE);
        char url[64];
        if (net_provision(ssid, pass, url, sizeof(url))) {
            serial_byte(ST_PROVISIONED, PK_STATE);
            const char *s[] = {url};
            serial_send(PK_RESULT, out, build_result(CMD_WIFI, s, 1, out, sizeof(out)));
        } else {
            serial_byte(ERR_CANT_CONNECT, PK_ERROR);
            serial_byte(ST_AUTHORIZED, PK_STATE);
        }
        break;
    }
    default:
        serial_byte(ERR_UNKNOWN_RPC, PK_ERROR);
    }
}

static void serial_task(void *arg)
{
    uint8_t buf[9 + 255 + 1];
    size_t n = 0;
    while (true) {
        uint8_t b;
        if (usb_serial_jtag_read_bytes(&b, 1, portMAX_DELAY) != 1) continue;
        // Re-sync on the header: keep only bytes that match "IMPROV" so far.
        if (n < 6 && b != (uint8_t)"IMPROV"[n]) {
            n = (b == 'I') ? 1 : 0;
            if (n) buf[0] = b;
            continue;
        }
        buf[n++] = b;
        if (n < 9) continue;
        size_t want = 9 + buf[8] + 1;
        if (n < want) continue;
        uint8_t sum = 0;
        for (size_t i = 0; i < want - 1; i++) sum += buf[i];
        if (buf[6] == 1 && buf[7] == PK_RPC && sum == buf[want - 1]) {
            serial_handle_rpc(buf + 9, buf[8]);
        } else if (buf[7] == PK_RPC) {
            serial_byte(ERR_INVALID_RPC, PK_ERROR);
        }
        n = 0;
    }
}

// ---------- Bluetooth LE transport (NimBLE) ----------
#if CONFIG_SUPPLY_IMPROV_BLE

// 00467768-6228-2272-4663-2774782680xx, little-endian for NimBLE.
#define IMPROV_UUID(last) BLE_UUID128_INIT(last, 0x80, 0x26, 0x78, 0x74, 0x27, 0x63, 0x46, 0x72, 0x22, 0x28, 0x62, 0x68, 0x77, 0x46, 0x00)
static const ble_uuid128_t uuid_svc = IMPROV_UUID(0x00);
static const ble_uuid128_t uuid_state = IMPROV_UUID(0x01);
static const ble_uuid128_t uuid_error = IMPROV_UUID(0x02);
static const ble_uuid128_t uuid_rpc = IMPROV_UUID(0x03);
static const ble_uuid128_t uuid_result = IMPROV_UUID(0x04);
static const ble_uuid128_t uuid_caps = IMPROV_UUID(0x05);

static uint16_t h_state, h_error, h_result;
static uint8_t s_state = ST_AUTHORIZED, s_error = ERR_NONE;
static uint8_t s_result[130];
static size_t s_result_len;
static uint8_t s_own_addr_type;
static TaskHandle_t s_ble_worker;
static uint8_t s_pending[260];
static size_t s_pending_len;
static volatile bool s_ble_running;

static void ble_advertise(void);

static void ble_set_state(uint8_t st)
{
    s_state = st;
    ble_gatts_chr_updated(h_state);
    ble_advertise();  // service data carries the state too
}

static void ble_set_error(uint8_t e)
{
    s_error = e;
    ble_gatts_chr_updated(h_error);
}

static void ble_set_result(const uint8_t *body, size_t len)
{
    if (len + 1 > sizeof(s_result)) return;
    memcpy(s_result, body, len);
    uint8_t sum = 0;
    for (size_t i = 0; i < len; i++) sum += body[i];
    s_result[len] = sum;
    s_result_len = len + 1;
    ble_gatts_chr_updated(h_result);
}

// Provisioning blocks for up to 20 s, so it runs here rather than in the NimBLE host task.
static void ble_worker(void *arg)
{
    while (true) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        const uint8_t *d = s_pending;
        size_t len = s_pending_len;
        uint8_t out[128];
        uint8_t sum = 0;
        for (size_t i = 0; i + 1 < len; i++) sum += d[i];
        if (len < 3 || 3u + d[1] > len || sum != d[2 + d[1]]) {
            ble_set_error(ERR_INVALID_RPC);
            continue;
        }
        ble_set_error(ERR_NONE);
        if (d[0] == CMD_WIFI) {
            char ssid[SETTINGS_SSID_MAX + 1], pass[SETTINGS_PASS_MAX + 1];
            if (!parse_wifi(d + 2, d[1], ssid, pass)) {
                ble_set_error(ERR_INVALID_RPC);
                continue;
            }
            ble_set_state(ST_PROVISIONING);
            char url[64];
            if (net_provision(ssid, pass, url, sizeof(url))) {
                const char *s[] = {url};
                ble_set_result(out, build_result(CMD_WIFI, s, 1, out, sizeof(out)));
                ble_set_state(ST_PROVISIONED);
            } else {
                ble_set_error(ERR_CANT_CONNECT);
                ble_set_state(ST_AUTHORIZED);
            }
        } else if (d[0] == CMD_INFO) {
            ble_set_result(out, result_info(out, sizeof(out)));
        } else {
            ble_set_error(ERR_UNKNOWN_RPC);
        }
    }
}

static int chr_access(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    const ble_uuid_t *u = ctxt->chr->uuid;
    if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        if (ble_uuid_cmp(u, &uuid_state.u) == 0) return os_mbuf_append(ctxt->om, &s_state, 1) ? BLE_ATT_ERR_INSUFFICIENT_RES : 0;
        if (ble_uuid_cmp(u, &uuid_error.u) == 0) return os_mbuf_append(ctxt->om, &s_error, 1) ? BLE_ATT_ERR_INSUFFICIENT_RES : 0;
        if (ble_uuid_cmp(u, &uuid_result.u) == 0) return os_mbuf_append(ctxt->om, s_result, s_result_len) ? BLE_ATT_ERR_INSUFFICIENT_RES : 0;
        if (ble_uuid_cmp(u, &uuid_caps.u) == 0) {
            uint8_t caps = 0;  // no "identify"
            return os_mbuf_append(ctxt->om, &caps, 1) ? BLE_ATT_ERR_INSUFFICIENT_RES : 0;
        }
        return BLE_ATT_ERR_UNLIKELY;
    }
    if (ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR && ble_uuid_cmp(u, &uuid_rpc.u) == 0) {
        uint16_t len = 0;
        if (ble_hs_mbuf_to_flat(ctxt->om, s_pending, sizeof(s_pending), &len) != 0) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        s_pending_len = len;
        xTaskNotifyGive(s_ble_worker);
        return 0;
    }
    return BLE_ATT_ERR_UNLIKELY;
}

static const struct ble_gatt_svc_def gatt_svcs[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &uuid_svc.u,
        .characteristics = (struct ble_gatt_chr_def[]){
            {.uuid = &uuid_state.u, .access_cb = chr_access, .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY, .val_handle = &h_state},
            {.uuid = &uuid_error.u, .access_cb = chr_access, .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY, .val_handle = &h_error},
            {.uuid = &uuid_rpc.u, .access_cb = chr_access, .flags = BLE_GATT_CHR_F_WRITE},
            {.uuid = &uuid_result.u, .access_cb = chr_access, .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY, .val_handle = &h_result},
            {.uuid = &uuid_caps.u, .access_cb = chr_access, .flags = BLE_GATT_CHR_F_READ},
            {0},
        },
    },
    {0},
};

static int gap_event(struct ble_gap_event *ev, void *arg)
{
    if (ev->type == BLE_GAP_EVENT_DISCONNECT || ev->type == BLE_GAP_EVENT_ADV_COMPLETE) {
        ble_advertise();
    }
    return 0;
}

static void ble_advertise(void)
{
    if (!s_ble_running) return;
    ble_gap_adv_stop();
    struct ble_hs_adv_fields f = {0};
    f.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    f.uuids128 = &uuid_svc;
    f.num_uuids128 = 1;
    f.uuids128_is_complete = 1;
    // Service data 0x4677: state, capabilities, 4 reserved bytes (lets HA show the state before connecting).
    static uint8_t svc_data[2 + 6];
    svc_data[0] = 0x77;
    svc_data[1] = 0x46;
    memset(svc_data + 2, 0, 6);
    svc_data[2] = s_state;
    f.svc_data_uuid16 = svc_data;
    f.svc_data_uuid16_len = sizeof(svc_data);
    if (ble_gap_adv_set_fields(&f) != 0) {
        ESP_LOGW(TAG, "ble: advertising data too long");
        return;
    }
    struct ble_hs_adv_fields rsp = {0};
    const char *name = net_device_name();
    rsp.name = (const uint8_t *)name;
    rsp.name_len = strlen(name);
    rsp.name_is_complete = 1;
    ble_gap_adv_rsp_set_fields(&rsp);
    struct ble_gap_adv_params p = {.conn_mode = BLE_GAP_CONN_MODE_UND, .disc_mode = BLE_GAP_DISC_MODE_GEN};
    ble_gap_adv_start(s_own_addr_type, NULL, BLE_HS_FOREVER, &p, gap_event, NULL);
}

static void on_sync(void)
{
    ble_hs_util_ensure_addr(0);
    ble_hs_id_infer_auto(0, &s_own_addr_type);
    ble_advertise();
    ESP_LOGI(TAG, "ble: advertising as \"%s\" for %d min", net_device_name(), CONFIG_SUPPLY_IMPROV_BLE_MINUTES);
}

static void host_task(void *arg)
{
    nimble_port_run();
    nimble_port_freertos_deinit();
}

static void ble_stop(void *arg)
{
    if (!s_ble_running) return;
    s_ble_running = false;
    ble_gap_adv_stop();
    nimble_port_stop();
    nimble_port_deinit();
    ESP_LOGI(TAG, "ble: setup window over, Bluetooth off");
}

static void ble_start(void)
{
    if (nimble_port_init() != ESP_OK) {
        ESP_LOGE(TAG, "ble: init failed");
        return;
    }
    ble_hs_cfg.sync_cb = on_sync;
    ble_svc_gap_init();
    ble_svc_gatt_init();
    ble_svc_gap_device_name_set(net_device_name());
    if (ble_gatts_count_cfg(gatt_svcs) != 0 || ble_gatts_add_svcs(gatt_svcs) != 0) {
        ESP_LOGE(TAG, "ble: GATT setup failed");
        return;
    }
    s_state = current_state();
    s_ble_running = true;
    xTaskCreate(ble_worker, "improv_ble", 4096, NULL, 4, &s_ble_worker);
    nimble_port_freertos_init(host_task);

    static esp_timer_handle_t t;
    const esp_timer_create_args_t args = {.callback = ble_stop, .name = "improv_ble", .dispatch_method = ESP_TIMER_TASK};
    if (esp_timer_create(&args, &t) == ESP_OK) {
        esp_timer_start_once(t, (uint64_t)CONFIG_SUPPLY_IMPROV_BLE_MINUTES * 60 * 1000000);
    }
}
#endif  // CONFIG_SUPPLY_IMPROV_BLE

void improv_start(void)
{
    usb_serial_jtag_driver_config_t cfg = USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT();
    if (usb_serial_jtag_driver_install(&cfg) == ESP_OK) {
        usb_serial_jtag_vfs_use_driver();  // route log output through the driver too, so the two don't interleave
        xTaskCreate(serial_task, "improv_ser", 4096, NULL, 4, NULL);
    } else {
        ESP_LOGW(TAG, "serial: USB Serial/JTAG driver unavailable, Improv over USB off");
    }
#if CONFIG_SUPPLY_IMPROV_BLE
    if (settings_get()->wifi_ssid[0] == '\0' && !settings_password_on()) {  // only until it has a home network
        ble_start();
    }
#endif
}
