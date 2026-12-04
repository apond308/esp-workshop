// SPDX-License-Identifier: MIT
#include "settings.h"

#include <string.h>
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "nvs.h"
#include "sdkconfig.h"

// secrets.h is optional (gitignored). It only supplies defaults for development builds.
#if __has_include("secrets.h")
#include "secrets.h"
#endif
#ifndef WIFI_SSID
#define WIFI_SSID ""
#endif
#ifndef WIFI_PASSWORD
#define WIFI_PASSWORD ""
#endif
#ifndef HOTSPOT_PASSWORD
#define HOTSPOT_PASSWORD "picopd-supply"
#endif
#ifndef DEVICE_PASSWORD
#define DEVICE_PASSWORD ""
#endif

static const char *TAG = "settings";
static const char *NS = "settings";
static settings_t s_set;

static void load_str(nvs_handle_t h, const char *key, char *dst, size_t len)
{
    size_t n = len;
    char tmp[SETTINGS_URL_MAX + 1];
    if (len <= sizeof(tmp) && nvs_get_str(h, key, tmp, &n) == ESP_OK) {
        strlcpy(dst, tmp, len);
    }
}

static void boot_counter_clear(void *arg)
{
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_u8(h, "boots", 0);
        nvs_commit(h);
        nvs_close(h);
    }
}

// Three quick power-ons in a row = factory-reset the settings (not the firmware).
static void power_cycle_reset_check(void)
{
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READWRITE, &h) != ESP_OK) {
        return;
    }
    uint8_t boots = 0;
    nvs_get_u8(h, "boots", &boots);
    boots = (esp_reset_reason() == ESP_RST_POWERON) ? boots + 1 : 0;
    if (boots >= SETTINGS_RESET_COUNT) {
        ESP_LOGW(TAG, "settings: %d quick power-cycles, clearing Wi-Fi and passwords", boots);
        nvs_erase_key(h, "wifi_ssid");
        nvs_erase_key(h, "wifi_pass");
        nvs_erase_key(h, "ap_pass");
        nvs_erase_key(h, "dev_pass");
        nvs_erase_key(h, "mqtt_url");
        nvs_erase_key(h, "mqtt_user");
        nvs_erase_key(h, "mqtt_pass");
        nvs_set_u8(h, "wiped", 1);  // tells settings_init() to ignore compiled-in defaults too
        boots = 0;
    }
    nvs_set_u8(h, "boots", boots);
    nvs_commit(h);
    nvs_close(h);

    if (boots > 0) {
        static esp_timer_handle_t t;
        const esp_timer_create_args_t args = {.callback = boot_counter_clear, .name = "boots"};
        if (esp_timer_create(&args, &t) == ESP_OK) {
            esp_timer_start_once(t, (uint64_t)SETTINGS_RESET_WINDOW_S * 1000000);
        }
    }
}

void settings_init(void)
{
    power_cycle_reset_check();

    nvs_handle_t h;
    uint8_t wiped = 0;
    bool have_nvs = nvs_open(NS, NVS_READONLY, &h) == ESP_OK;
    if (have_nvs) {
        nvs_get_u8(h, "wiped", &wiped);
    }

    memset(&s_set, 0, sizeof(s_set));
    if (!wiped) {
        strlcpy(s_set.wifi_ssid, WIFI_SSID, sizeof(s_set.wifi_ssid));
        strlcpy(s_set.wifi_pass, WIFI_PASSWORD, sizeof(s_set.wifi_pass));
        strlcpy(s_set.dev_pass, DEVICE_PASSWORD, sizeof(s_set.dev_pass));
    }
    strlcpy(s_set.ap_pass, HOTSPOT_PASSWORD, sizeof(s_set.ap_pass));

    if (have_nvs) {
        load_str(h, "wifi_ssid", s_set.wifi_ssid, sizeof(s_set.wifi_ssid));
        load_str(h, "wifi_pass", s_set.wifi_pass, sizeof(s_set.wifi_pass));
        load_str(h, "ap_pass", s_set.ap_pass, sizeof(s_set.ap_pass));
        load_str(h, "dev_pass", s_set.dev_pass, sizeof(s_set.dev_pass));
        load_str(h, "mqtt_url", s_set.mqtt_url, sizeof(s_set.mqtt_url));
        load_str(h, "mqtt_user", s_set.mqtt_user, sizeof(s_set.mqtt_user));
        load_str(h, "mqtt_pass", s_set.mqtt_pass, sizeof(s_set.mqtt_pass));
        nvs_close(h);
    }
    if (strlen(s_set.ap_pass) < SETTINGS_PASS_MIN) {
        strlcpy(s_set.ap_pass, "picopd-supply", sizeof(s_set.ap_pass));  // WPA2 needs 8+
    }
    ESP_LOGI(TAG, "settings: home Wi-Fi %s, device password %s, Home Assistant MQTT %s",
             s_set.wifi_ssid[0] ? "set" : "not set", settings_password_on() ? "on" : "off (page open)",
             s_set.mqtt_url[0] ? s_set.mqtt_url : "off");
}

const settings_t *settings_get(void) { return &s_set; }

bool settings_password_on(void)
{
#if CONFIG_SUPPLY_WEB_PASSWORD
    return s_set.dev_pass[0] != '\0';
#else
    return false;
#endif
}

esp_err_t settings_save(const settings_t *s)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NS, NVS_READWRITE, &h);
    if (err != ESP_OK) {
        return err;
    }
    err = nvs_set_str(h, "wifi_ssid", s->wifi_ssid);
    if (err == ESP_OK) err = nvs_set_str(h, "wifi_pass", s->wifi_pass);
    if (err == ESP_OK) err = nvs_set_str(h, "ap_pass", s->ap_pass);
    if (err == ESP_OK) err = nvs_set_str(h, "dev_pass", s->dev_pass);
    if (err == ESP_OK) err = nvs_set_str(h, "mqtt_url", s->mqtt_url);
    if (err == ESP_OK) err = nvs_set_str(h, "mqtt_user", s->mqtt_user);
    if (err == ESP_OK) err = nvs_set_str(h, "mqtt_pass", s->mqtt_pass);
    if (err == ESP_OK) err = nvs_set_u8(h, "wiped", 0);
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    if (err == ESP_OK) {
        s_set = *s;
        ESP_LOGI(TAG, "settings: saved");
    }
    return err;
}

bool settings_check_password(const char *pass)
{
    if (!settings_password_on() || pass == NULL) {
        return false;
    }
    size_t a = strlen(pass), b = strlen(s_set.dev_pass);
    unsigned diff = (unsigned)(a ^ b);
    for (size_t i = 0; i < b; i++) {
        diff |= (unsigned char)s_set.dev_pass[i] ^ (unsigned char)(i < a ? pass[i] : 0);
    }
    return diff == 0;
}
