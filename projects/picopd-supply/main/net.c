// Wi-Fi (home network, else its own hotspot), mDNS (picopd.local), the web page, JSON API and OTA upload.
#include "net.h"

#include <stdio.h>
#include <string.h>
#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "mdns.h"
#include "secrets.h"
#include "supply.h"

static const char *TAG = "net";

#define STA_TIMEOUT_MS 15000
#define GOT_IP_BIT BIT0

static EventGroupHandle_t s_events;
static volatile net_mode_t s_mode = NET_CONNECTING;
static volatile bool s_ota_running;
static char s_ip[16] = "";

extern const char index_html_start[] asm("_binary_index_html_start");
extern const char index_html_end[] asm("_binary_index_html_end");

net_mode_t net_mode(void) { return s_mode; }
bool net_ota_running(void) { return s_ota_running; }

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED && s_mode != NET_HOTSPOT) {
        if (s_mode == NET_STATION) {
            ESP_LOGW(TAG, "Wi-Fi lost, reconnecting");
            s_mode = NET_CONNECTING;
        }
        esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *e = data;
        snprintf(s_ip, sizeof(s_ip), IPSTR, IP2STR(&e->ip_info.ip));
        int8_t rssi = 0;
        wifi_ap_record_t ap;
        if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
            rssi = ap.rssi;
        }
        ESP_LOGI(TAG, "wifi: connected, IP %s, RSSI %d dBm, http://%s.local/", s_ip, rssi, NET_HOSTNAME);
        s_mode = NET_STATION;
        xEventGroupSetBits(s_events, GOT_IP_BIT);
    }
}

static void start_hotspot(void)
{
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
    wifi_config_t ap = {.ap = {.channel = 6, .max_connection = 3, .authmode = WIFI_AUTH_WPA2_PSK}};
    int n = snprintf((char *)ap.ap.ssid, sizeof(ap.ap.ssid), "PicoPD-%02X%02X", mac[4], mac[5]);
    ap.ap.ssid_len = n;
    strlcpy((char *)ap.ap.password, HOTSPOT_PASSWORD, sizeof(ap.ap.password));
    s_mode = NET_HOTSPOT;
    esp_wifi_disconnect();
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap));
    strlcpy(s_ip, "192.168.4.1", sizeof(s_ip));
    ESP_LOGW(TAG, "wifi: hotspot \"%s\" up, open http://192.168.4.1/", ap.ap.ssid);
}

// ---------- HTTP ----------

static esp_err_t send_json(httpd_req_t *req, const char *json)
{
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_sendstr(req, json);
}

static esp_err_t h_index(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html");
    return httpd_resp_send(req, index_html_start, index_html_end - index_html_start);
}

static esp_err_t h_status(httpd_req_t *req)
{
    supply_state_t s;
    supply_get(&s);
    char buf[1800];
    int n = snprintf(buf, sizeof(buf),
                     "{\"chip_ok\":%s,\"output\":%s,\"mode\":\"%s\",\"trip\":\"%s\",\"mv\":%" PRIu32
                     ",\"ma\":%" PRIu32 ",\"temp_c\":%d,\"vreq_mv\":%" PRIu32 ",\"ireq_ma\":%" PRIu32
                     ",\"sel\":%d,\"set_mv\":%" PRIu32 ",\"limit_ma\":%" PRIu32 ",\"i2c_errors\":%" PRIu32
                     ",\"ma_raw\":%" PRIu32 ",\"zero_ma\":%" PRIu32 ",\"opmode\":%d,\"pdconfig\":%d,\"epr_allowed\":%s,\"version\":\"%s\",\"uptime_s\":%" PRIu64 ",\"pdos\":[",
                     s.chip_ok ? "true" : "false", s.output_on ? "true" : "false", supply_mode_name(s.mode),
                     supply_trip_name(s.trip), s.mv, s.ma, s.temp_c, s.vreq_mv, s.ireq_ma, s.sel_index, s.set_mv,
                     s.limit_ma, s.i2c_errors, s.ma_raw, s.zero_ma, s.opmode, s.pdconfig, s.epr_allowed ? "true" : "false", esp_app_get_description()->version,
                     (uint64_t)(esp_timer_get_time() / 1000000));
    bool first = true;
    for (int i = 0; i < AP_MAX_PDO && n < (int)sizeof(buf) - 100; i++) {
        const pdo_t *p = &s.pdos[i];
        if (p->kind == PDO_NONE) {
            continue;
        }
        n += snprintf(buf + n, sizeof(buf) - n,
                      "%s{\"index\":%d,\"kind\":\"%s\",\"min_mv\":%" PRIu32 ",\"max_mv\":%" PRIu32
                      ",\"max_ma\":%" PRIu32 "}",
                      first ? "" : ",", p->index, ap_kind_name(p->kind), p->min_mv, p->max_mv, p->max_ma);
        first = false;
    }
    snprintf(buf + n, sizeof(buf) - n, "]}");
    return send_json(req, buf);
}

static int query_int(httpd_req_t *req, const char *key, int def)
{
    char q[96], v[16];
    if (httpd_req_get_url_query_str(req, q, sizeof(q)) == ESP_OK && httpd_query_key_value(q, key, v, sizeof(v)) == ESP_OK) {
        return atoi(v);
    }
    return def;
}

static esp_err_t h_output(httpd_req_t *req)
{
    int on = query_int(req, "on", -1);
    if (on != 0 && on != 1) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "use ?on=0 or ?on=1");
        return ESP_FAIL;
    }
    supply_output(on == 1);
    return send_json(req, "{\"ok\":true}");
}

static esp_err_t h_epr(httpd_req_t *req)
{
    int on = query_int(req, "on", -1);
    if (on != 0 && on != 1) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "use ?on=0 or ?on=1");
        return ESP_FAIL;
    }
    supply_allow_epr(on == 1);
    return send_json(req, "{\"ok\":true}");
}

static esp_err_t h_set(httpd_req_t *req)
{
    int pdo = query_int(req, "pdo", 0), mv = query_int(req, "mv", 0), ma = query_int(req, "ma", 0);
    if (supply_set(pdo, mv, ma) != ESP_OK) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Not available: check the voltage, the current limit, or unlock 28 V first");
        return ESP_FAIL;
    }
    return send_json(req, "{\"ok\":true}");
}

static esp_err_t h_ota(httpd_req_t *req)
{
    const esp_partition_t *part = esp_ota_get_next_update_partition(NULL);
    if (part == NULL || req->content_len == 0 || req->content_len > part->size) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "no OTA partition, or bad size");
        return ESP_FAIL;
    }
    supply_output(false);  // never update with the output live
    s_ota_running = true;
    ESP_LOGW(TAG, "ota: receiving %d bytes into %s", req->content_len, part->label);
    esp_ota_handle_t ota;
    esp_err_t err = esp_ota_begin(part, OTA_SIZE_UNKNOWN, &ota);
    static char chunk[2048];
    int left = req->content_len;
    while (err == ESP_OK && left > 0) {
        int r = httpd_req_recv(req, chunk, left < (int)sizeof(chunk) ? left : (int)sizeof(chunk));
        if (r == HTTPD_SOCK_ERR_TIMEOUT) {
            continue;
        }
        if (r <= 0) {
            err = ESP_FAIL;
            break;
        }
        err = esp_ota_write(ota, chunk, r);
        left -= r;
    }
    if (err == ESP_OK) {
        err = esp_ota_end(ota);
    } else {
        esp_ota_abort(ota);
    }
    if (err == ESP_OK) {
        err = esp_ota_set_boot_partition(part);
    }
    s_ota_running = false;
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "ota: failed: %s", esp_err_to_name(err));
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, esp_err_to_name(err));
        return ESP_FAIL;
    }
    ESP_LOGW(TAG, "ota: done, rebooting");
    send_json(req, "{\"ok\":true,\"rebooting\":true}");
    vTaskDelay(pdMS_TO_TICKS(500));
    esp_restart();
    return ESP_OK;
}

static void start_http(void)
{
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.stack_size = 6144;
    cfg.recv_wait_timeout = 10;
    httpd_handle_t srv;
    ESP_ERROR_CHECK(httpd_start(&srv, &cfg));
    const httpd_uri_t uris[] = {
        {.uri = "/", .method = HTTP_GET, .handler = h_index},
        {.uri = "/api/status", .method = HTTP_GET, .handler = h_status},
        {.uri = "/api/output", .method = HTTP_POST, .handler = h_output},
        {.uri = "/api/set", .method = HTTP_POST, .handler = h_set},
        {.uri = "/api/epr", .method = HTTP_POST, .handler = h_epr},
        {.uri = "/api/ota", .method = HTTP_POST, .handler = h_ota},
    };
    for (size_t i = 0; i < sizeof(uris) / sizeof(uris[0]); i++) {
        ESP_ERROR_CHECK(httpd_register_uri_handler(srv, &uris[i]));
    }
    ESP_LOGI(TAG, "http: server up");
}

void net_start(void)
{
    s_events = xEventGroupCreate();
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_t *sta = esp_netif_create_default_wifi_sta();
    esp_netif_create_default_wifi_ap();
    esp_netif_set_hostname(sta, NET_HOSTNAME);

    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));

    wifi_config_t sta_cfg = {0};
    strlcpy((char *)sta_cfg.sta.ssid, WIFI_SSID, sizeof(sta_cfg.sta.ssid));
    strlcpy((char *)sta_cfg.sta.password, WIFI_PASSWORD, sizeof(sta_cfg.sta.password));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &sta_cfg));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_LOGI(TAG, "wifi: joining \"%s\"", WIFI_SSID);

    ESP_ERROR_CHECK(mdns_init());
    mdns_hostname_set(NET_HOSTNAME);
    mdns_instance_name_set("PicoPD bench supply");
    mdns_service_add(NULL, "_http", "_tcp", 80, NULL, 0);

    start_http();

    EventBits_t bits = xEventGroupWaitBits(s_events, GOT_IP_BIT, pdFALSE, pdTRUE, pdMS_TO_TICKS(STA_TIMEOUT_MS));
    if (!(bits & GOT_IP_BIT)) {
        start_hotspot();
    }
}
