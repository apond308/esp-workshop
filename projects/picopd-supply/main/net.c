// SPDX-License-Identifier: MIT
// Wi-Fi (home network, else its own hotspot), mDNS (tinybench.local), the web page, JSON API and OTA upload.
// The page and API are open by default. With CONFIG_SUPPLY_WEB_PASSWORD on and a device password saved,
// every page and API call needs it (HTTP Basic auth, any user name).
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
#include "settings.h"
#include "supply.h"
#include "variant.h"

static const char *TAG = "net";

#define STA_TIMEOUT_MS 15000
#define GOT_IP_BIT BIT0

static EventGroupHandle_t s_events;
static volatile net_mode_t s_mode = NET_CONNECTING;
static volatile bool s_ota_running;
static char s_ip[16] = "";

extern const char index_html_start[] asm("_binary_index_html_start");
extern const char index_html_end[] asm("_binary_index_html_end");
extern const char setup_html_start[] asm("_binary_setup_html_start");
extern const char setup_html_end[] asm("_binary_setup_html_end");

static char s_name[24] = CONFIG_SUPPLY_NAME;

net_mode_t net_mode(void) { return s_mode; }
const char *net_device_name(void) { return s_name; }
const char *net_ip(void) { return s_ip; }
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
    wifi_config_t ap = {.ap = {.channel = 6, .max_connection = 3, .authmode = WIFI_AUTH_WPA2_PSK}};
    ap.ap.ssid_len = strlcpy((char *)ap.ap.ssid, s_name, sizeof(ap.ap.ssid));
    strlcpy((char *)ap.ap.password, settings_get()->ap_pass, sizeof(ap.ap.password));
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

// ---------- auth ----------

static int b64_val(char c)
{
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

// Decodes standard base64 into out (NUL-terminated). Returns false on bad input or overflow.
static bool b64_decode(const char *in, char *out, size_t out_len)
{
    size_t o = 0;
    uint32_t acc = 0;
    int bits = 0;
    for (; *in && *in != '='; in++) {
        int v = b64_val(*in);
        if (v < 0) return false;
        acc = (acc << 6) | (uint32_t)v;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            if (o + 1 >= out_len) return false;
            out[o++] = (char)((acc >> bits) & 0xFF);
        }
    }
    out[o] = '\0';
    return true;
}

// True when the request carries the device password as HTTP Basic auth (user name ignored).
static bool authorized(httpd_req_t *req)
{
    char hdr[160], dec[120];
    if (httpd_req_get_hdr_value_str(req, "Authorization", hdr, sizeof(hdr)) != ESP_OK ||
        strncmp(hdr, "Basic ", 6) != 0 || !b64_decode(hdr + 6, dec, sizeof(dec))) {
        return false;
    }
    const char *colon = strchr(dec, ':');
    return colon != NULL && settings_check_password(colon + 1);
}

// Gate for every handler. No password (the default): always allowed. Password on: ask the browser
// for it (it remembers it for later fetches).
static bool require_auth(httpd_req_t *req)
{
    if (!settings_password_on() || authorized(req)) {
        return true;
    }
    httpd_resp_set_status(req, "401 Unauthorized");
    httpd_resp_set_hdr(req, "WWW-Authenticate", "Basic realm=\"" NET_HOSTNAME " supply\", charset=\"UTF-8\"");
    httpd_resp_sendstr(req, "Password required (any user name)");
    return false;
}

#define AUTH_OR_RETURN(req) \
    do {                    \
        if (!require_auth(req)) return ESP_OK; \
    } while (0)

static esp_err_t h_index(httpd_req_t *req)
{
    AUTH_OR_RETURN(req);
    httpd_resp_set_type(req, "text/html");
    return httpd_resp_send(req, index_html_start, index_html_end - index_html_start);
}

static esp_err_t h_status(httpd_req_t *req)
{
    AUTH_OR_RETURN(req);
    supply_state_t s;
    supply_get(&s);
    char buf[1800];
    int n = snprintf(buf, sizeof(buf),
                     "{\"chip_ok\":%s,\"output\":%s,\"mode\":\"%s\",\"trip\":\"%s\",\"mv\":%" PRIu32
                     ",\"ma\":%" PRIu32 ",\"temp_c\":%d,\"vreq_mv\":%" PRIu32 ",\"ireq_ma\":%" PRIu32
                     ",\"sel\":%d,\"set_mv\":%" PRIu32 ",\"limit_ma\":%" PRIu32 ",\"i2c_errors\":%" PRIu32
                     ",\"ma_raw\":%" PRIu32 ",\"zero_ma\":%" PRIu32 ",\"opmode\":%d,\"pdconfig\":%d,\"epr_allowed\":%s,\"version\":\"%s\",\"variant\":\"%s\",\"uptime_s\":%" PRIu64 ",\"pdos\":[",
                     s.chip_ok ? "true" : "false", s.output_on ? "true" : "false", supply_mode_name(s.mode),
                     supply_trip_name(s.trip), s.mv, s.ma, s.temp_c, s.vreq_mv, s.ireq_ma, s.sel_index, s.set_mv,
                     s.limit_ma, s.i2c_errors, s.ma_raw, s.zero_ma, s.opmode, s.pdconfig, s.epr_allowed ? "true" : "false", esp_app_get_description()->version, VARIANT_NAME,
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
    AUTH_OR_RETURN(req);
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
    AUTH_OR_RETURN(req);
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
    AUTH_OR_RETURN(req);
    int pdo = query_int(req, "pdo", 0), mv = query_int(req, "mv", 0), ma = query_int(req, "ma", 0);
    if (supply_set(pdo, mv, ma) != ESP_OK) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Not available: check the voltage, the current limit, or unlock 28 V first");
        return ESP_FAIL;
    }
    return send_json(req, "{\"ok\":true}");
}

static esp_err_t h_ota(httpd_req_t *req)
{
    AUTH_OR_RETURN(req);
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

// ---------- setup ----------

// Decodes an application/x-www-form-urlencoded value in place.
static void url_decode(char *s)
{
    char *o = s;
    for (; *s; s++) {
        if (*s == '+') {
            *o++ = ' ';
        } else if (*s == '%' && s[1] && s[2]) {
            char hex[3] = {s[1], s[2], 0};
            *o++ = (char)strtol(hex, NULL, 16);
            s += 2;
        } else {
            *o++ = *s;
        }
    }
    *o = '\0';
}

static bool form_get(const char *body, const char *key, char *out, size_t len)
{
    char raw[3 * SETTINGS_URL_MAX + 4];
    if (httpd_query_key_value(body, key, raw, sizeof(raw)) != ESP_OK) {
        out[0] = '\0';
        return false;
    }
    url_decode(raw);
    if (strlen(raw) >= len) {
        return false;
    }
    strlcpy(out, raw, len);
    return true;
}

static esp_err_t h_setup_page(httpd_req_t *req)
{
    AUTH_OR_RETURN(req);
    httpd_resp_set_type(req, "text/html");
    return httpd_resp_send(req, setup_html_start, setup_html_end - setup_html_start);
}

// Appends ,"key":"value" with " and \\ escaped and control characters dropped. Returns bytes written.
static size_t json_str_field(char *out, size_t cap, const char *key, const char *val)
{
    size_t n = snprintf(out, cap, ",\"%s\":\"", key);
    for (const char *c = val; *c && n + 4 < cap; c++) {
        if ((unsigned char)*c < 0x20) continue;
        if (*c == '"' || *c == '\\') out[n++] = '\\';
        out[n++] = *c;
    }
    if (n + 2 < cap) {
        out[n++] = '"';
        out[n] = '\0';
    }
    return n;
}

// GET /api/setup: what the setup page needs to pre-fill (never returns passwords).
static esp_err_t h_setup_info(httpd_req_t *req)
{
    AUTH_OR_RETURN(req);
    char buf[512];
    const settings_t *st = settings_get();
    size_t n = snprintf(buf, sizeof(buf), "{\"password_option\":%s,\"password_on\":%s",
                        SETTINGS_PASSWORD_OPTION ? "true" : "false", settings_password_on() ? "true" : "false");
    n += json_str_field(buf + n, sizeof(buf) - n, "wifi_ssid", st->wifi_ssid);
    n += json_str_field(buf + n, sizeof(buf) - n, "mqtt_url", st->mqtt_url);
    n += json_str_field(buf + n, sizeof(buf) - n, "mqtt_user", st->mqtt_user);
    snprintf(buf + n, sizeof(buf) - n, ",\"hostname\":\"%s\"}", NET_HOSTNAME);
    return send_json(req, buf);
}

// POST /api/setup (form body): wifi_ssid, wifi_pass, dev_pass, dev_pass_clear, ap_pass, mqtt_*.
// Empty password fields keep the old value; dev_pass_clear=1 removes the device password.
static esp_err_t h_setup_save(httpd_req_t *req)
{
    AUTH_OR_RETURN(req);
    char body[1024];
    if (req->content_len <= 0 || req->content_len >= (int)sizeof(body)) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "bad body size");
        return ESP_FAIL;
    }
    int got = 0;
    while (got < req->content_len) {
        int r = httpd_req_recv(req, body + got, req->content_len - got);
        if (r == HTTPD_SOCK_ERR_TIMEOUT) continue;
        if (r <= 0) return ESP_FAIL;
        got += r;
    }
    body[got] = '\0';

    settings_t s = *settings_get();
    char ssid[SETTINGS_SSID_MAX + 1], wpass[SETTINGS_PASS_MAX + 1], dpass[SETTINGS_PASS_MAX + 1], apass[SETTINGS_PASS_MAX + 1];
    form_get(body, "wifi_ssid", ssid, sizeof(ssid));
    form_get(body, "wifi_pass", wpass, sizeof(wpass));
    form_get(body, "dev_pass", dpass, sizeof(dpass));
    form_get(body, "ap_pass", apass, sizeof(apass));
    char murl[SETTINGS_URL_MAX + 1], muser[SETTINGS_PASS_MAX + 1], mpass[SETTINGS_PASS_MAX + 1];
    form_get(body, "mqtt_url", murl, sizeof(murl));
    form_get(body, "mqtt_user", muser, sizeof(muser));
    form_get(body, "mqtt_pass", mpass, sizeof(mpass));

    const char *err = NULL;
    char dclear[4];
    form_get(body, "dev_pass_clear", dclear, sizeof(dclear));
    if (!SETTINGS_PASSWORD_OPTION) dpass[0] = '\0';  // this build has no password option
    if (dpass[0] && strlen(dpass) < SETTINGS_PASS_MIN) {
        err = "The device password needs at least 8 characters";
    } else if (apass[0] && strlen(apass) < SETTINGS_PASS_MIN) {
        err = "The hotspot password needs at least 8 characters";
    } else if (wpass[0] && strlen(wpass) < SETTINGS_PASS_MIN) {
        err = "Wi-Fi passwords are at least 8 characters (leave it empty for an open network)";
    } else if (murl[0] && strncmp(murl, "mqtt://", 7) != 0 && strncmp(murl, "mqtts://", 8) != 0) {
        err = "The MQTT broker address starts with mqtt:// (e.g. mqtt://homeassistant.local)";
    }
    if (err) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, err);
        return ESP_FAIL;
    }
    bool ssid_changed = strcmp(ssid, s.wifi_ssid) != 0;
    strlcpy(s.wifi_ssid, ssid, sizeof(s.wifi_ssid));
    if (wpass[0] || ssid_changed) strlcpy(s.wifi_pass, wpass, sizeof(s.wifi_pass));  // new network = new password
    if (dclear[0] || !SETTINGS_PASSWORD_OPTION) s.dev_pass[0] = '\0';
    if (dpass[0]) strlcpy(s.dev_pass, dpass, sizeof(s.dev_pass));
    if (apass[0]) strlcpy(s.ap_pass, apass, sizeof(s.ap_pass));
    bool murl_changed = strcmp(murl, s.mqtt_url) != 0;
    strlcpy(s.mqtt_url, murl, sizeof(s.mqtt_url));
    strlcpy(s.mqtt_user, muser, sizeof(s.mqtt_user));
    if (mpass[0] || murl_changed) strlcpy(s.mqtt_pass, mpass, sizeof(s.mqtt_pass));

    if (settings_save(&s) != ESP_OK) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "could not save settings");
        return ESP_FAIL;
    }
    supply_output(false);  // the reboot below would drop it anyway; do it cleanly first
    send_json(req, "{\"ok\":true,\"rebooting\":true}");
    ESP_LOGW(TAG, "setup: saved, rebooting");
    vTaskDelay(pdMS_TO_TICKS(800));
    esp_restart();
    return ESP_OK;
}

static void start_http(void)
{
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.stack_size = 6144;
    cfg.recv_wait_timeout = 10;
    cfg.max_uri_handlers = 12;  // 9 registered below; the default of 8 would fail at boot
    httpd_handle_t srv;
    ESP_ERROR_CHECK(httpd_start(&srv, &cfg));
    const httpd_uri_t uris[] = {
        {.uri = "/", .method = HTTP_GET, .handler = h_index},
        {.uri = "/api/status", .method = HTTP_GET, .handler = h_status},
        {.uri = "/api/output", .method = HTTP_POST, .handler = h_output},
        {.uri = "/api/set", .method = HTTP_POST, .handler = h_set},
        {.uri = "/api/epr", .method = HTTP_POST, .handler = h_epr},
        {.uri = "/api/ota", .method = HTTP_POST, .handler = h_ota},
        {.uri = "/setup", .method = HTTP_GET, .handler = h_setup_page},
        {.uri = "/api/setup", .method = HTTP_GET, .handler = h_setup_info},
        {.uri = "/api/setup", .method = HTTP_POST, .handler = h_setup_save},
    };
    for (size_t i = 0; i < sizeof(uris) / sizeof(uris[0]); i++) {
        ESP_ERROR_CHECK(httpd_register_uri_handler(srv, &uris[i]));
    }
    ESP_LOGI(TAG, "http: server up");
}

bool net_provision(const char *ssid, const char *pass, char *url, size_t url_len)
{
    static volatile bool busy;
    if (busy || ssid[0] == '\0' || strlen(ssid) > SETTINGS_SSID_MAX || strlen(pass) > SETTINGS_PASS_MAX) {
        return false;
    }
    busy = true;
    ESP_LOGI(TAG, "provision: trying \"%s\"", ssid);
    wifi_mode_t mode = WIFI_MODE_STA;
    esp_wifi_get_mode(&mode);
    if (mode == WIFI_MODE_AP) {
        esp_wifi_set_mode(WIFI_MODE_APSTA);  // keep the hotspot up while we try
    }
    wifi_config_t sta = {0};
    strlcpy((char *)sta.sta.ssid, ssid, sizeof(sta.sta.ssid));
    strlcpy((char *)sta.sta.password, pass, sizeof(sta.sta.password));
    xEventGroupClearBits(s_events, GOT_IP_BIT);
    s_mode = NET_CONNECTING;
    esp_wifi_disconnect();
    esp_wifi_set_config(WIFI_IF_STA, &sta);
    esp_wifi_connect();
    EventBits_t bits = xEventGroupWaitBits(s_events, GOT_IP_BIT, pdFALSE, pdTRUE, pdMS_TO_TICKS(20000));
    bool ok = bits & GOT_IP_BIT;
    if (ok) {
        settings_t s = *settings_get();
        strlcpy(s.wifi_ssid, ssid, sizeof(s.wifi_ssid));
        strlcpy(s.wifi_pass, pass, sizeof(s.wifi_pass));
        settings_save(&s);
        esp_wifi_set_mode(WIFI_MODE_STA);
        snprintf(url, url_len, "http://%s/", s_ip);
        ESP_LOGI(TAG, "provision: joined, next stop %s", url);
    } else {
        ESP_LOGW(TAG, "provision: could not join \"%s\", back to the hotspot", ssid);
        start_hotspot();
    }
    busy = false;
    return ok;
}

void net_start(void)
{
    s_events = xEventGroupCreate();
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
    snprintf(s_name, sizeof(s_name), CONFIG_SUPPLY_NAME "-%02X%02X", mac[4], mac[5]);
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

    const settings_t *set = settings_get();
    bool have_sta = set->wifi_ssid[0] != '\0';
    if (have_sta) {
        wifi_config_t sta_cfg = {0};
        strlcpy((char *)sta_cfg.sta.ssid, set->wifi_ssid, sizeof(sta_cfg.sta.ssid));
        strlcpy((char *)sta_cfg.sta.password, set->wifi_pass, sizeof(sta_cfg.sta.password));
        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
        ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &sta_cfg));
        ESP_ERROR_CHECK(esp_wifi_start());
        ESP_LOGI(TAG, "wifi: joining \"%s\"", set->wifi_ssid);
    } else {
        ESP_LOGW(TAG, "wifi: no home network saved, going straight to the hotspot");
    }

    ESP_ERROR_CHECK(mdns_init());
    mdns_hostname_set(NET_HOSTNAME);
    mdns_instance_name_set(CONFIG_SUPPLY_NAME " bench supply");
    mdns_service_add(NULL, "_http", "_tcp", 80, NULL, 0);

    start_http();

    if (!have_sta) {
        start_hotspot();
        ESP_ERROR_CHECK(esp_wifi_start());
        return;
    }
    EventBits_t bits = xEventGroupWaitBits(s_events, GOT_IP_BIT, pdFALSE, pdTRUE, pdMS_TO_TICKS(STA_TIMEOUT_MS));
    if (!(bits & GOT_IP_BIT)) {
        start_hotspot();
    }
}
