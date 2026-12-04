// SPDX-License-Identifier: MIT
// User settings kept in NVS: home Wi-Fi, the hotspot password and the device password.
// They are entered on the setup page (/setup), so a prebuilt binary works for anyone.
// Optional compile-time defaults come from secrets.h (see secrets.example.h); NVS always wins.
#pragma once

#include <stdbool.h>
#include "esp_err.h"
#include "sdkconfig.h"

#if CONFIG_SUPPLY_WEB_PASSWORD
#define SETTINGS_PASSWORD_OPTION 1  // this build offers a device password on the Settings page
#else
#define SETTINGS_PASSWORD_OPTION 0
#endif

#define SETTINGS_SSID_MAX 32   // 802.11 limit
#define SETTINGS_PASS_MAX 63   // WPA2 passphrase limit, also used for the device password
#define SETTINGS_PASS_MIN 8
#define SETTINGS_URL_MAX 96

typedef struct {
    char wifi_ssid[SETTINGS_SSID_MAX + 1];  // empty = no home network, hotspot only
    char wifi_pass[SETTINGS_PASS_MAX + 1];
    char ap_pass[SETTINGS_PASS_MAX + 1];    // the fallback hotspot's WPA2 password
    char dev_pass[SETTINGS_PASS_MAX + 1];   // empty = no password (also ignored unless CONFIG_SUPPLY_WEB_PASSWORD)
    char mqtt_url[SETTINGS_URL_MAX + 1];    // e.g. mqtt://homeassistant.local; empty = Home Assistant off
    char mqtt_user[SETTINGS_PASS_MAX + 1];
    char mqtt_pass[SETTINGS_PASS_MAX + 1];
} settings_t;

// Call after nvs_flash_init(). Loads NVS values over the secrets.h defaults.
// Also runs the "power-cycle 3 times" reset: three power-ons in a row, each shorter than
// SETTINGS_RESET_WINDOW_S, wipe the saved settings so a forgotten password can be recovered
// without opening the case.
void settings_init(void);
const settings_t *settings_get(void);
bool settings_password_on(void);  // true when CONFIG_SUPPLY_WEB_PASSWORD is on and a device password is saved
esp_err_t settings_save(const settings_t *s);
bool settings_check_password(const char *pass);  // constant-time compare against dev_pass

#define SETTINGS_RESET_WINDOW_S 10
#define SETTINGS_RESET_COUNT 3
