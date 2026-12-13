#pragma once
#include <stdbool.h>
#include <stdint.h>
#define WIFI_MAX_RESULTS 5
typedef struct { char ssid[33]; int8_t rssi; bool open; } wifi_result_t;
void wifi_scan_start(void);                     // init Wi-Fi in station mode and start the scan task (idle until activated)
void wifi_scan_set_active(bool on);             // scan every ~6 s only while the Wi-Fi page is showing
int  wifi_scan_get(wifi_result_t *out, int max, bool *scanning);
