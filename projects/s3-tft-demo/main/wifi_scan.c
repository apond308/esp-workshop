#include "wifi_scan.h"
#include <stdlib.h>
#include <string.h>
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs_flash.h"

static const char *TAG = "wifi";
static volatile bool s_active, s_scanning;
static wifi_result_t s_res[WIFI_MAX_RESULTS];
static int s_n;
static SemaphoreHandle_t s_mx;

static int by_rssi(const void *a, const void *b)
{
    return ((const wifi_ap_record_t *)b)->rssi - ((const wifi_ap_record_t *)a)->rssi;
}

static void task(void *arg)
{
    while (true) {
        if (!s_active) { vTaskDelay(pdMS_TO_TICKS(200)); continue; }
        s_scanning = true;
        esp_err_t e = esp_wifi_scan_start(NULL, true);
        uint16_t n = 0;
        static wifi_ap_record_t rec[24];
        if (e == ESP_OK) {
            n = sizeof(rec) / sizeof(rec[0]);
            esp_wifi_scan_get_ap_records(&n, rec);
            qsort(rec, n, sizeof(rec[0]), by_rssi);
            xSemaphoreTake(s_mx, portMAX_DELAY);
            s_n = n < WIFI_MAX_RESULTS ? n : WIFI_MAX_RESULTS;
            for (int i = 0; i < s_n; i++) {
                strlcpy(s_res[i].ssid, (char *)rec[i].ssid, sizeof(s_res[i].ssid));
                s_res[i].rssi = rec[i].rssi;
                s_res[i].open = rec[i].authmode == WIFI_AUTH_OPEN;
            }
            xSemaphoreGive(s_mx);
            ESP_LOGI(TAG, "scan: %u networks, strongest %s (%d dBm)", n, n ? (char *)rec[0].ssid : "-", n ? rec[0].rssi : 0);
        } else {
            ESP_LOGW(TAG, "scan failed: %s", esp_err_to_name(e));
        }
        s_scanning = false;
        for (int i = 0; i < 60 && s_active; i++) vTaskDelay(pdMS_TO_TICKS(100));
    }
}

void wifi_scan_start(void)
{
    s_mx = xSemaphoreCreateMutex();
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());
    xTaskCreate(task, "wifi_scan", 4096, NULL, 3, NULL);
}

void wifi_scan_set_active(bool on) { s_active = on; }

int wifi_scan_get(wifi_result_t *out, int max, bool *scanning)
{
    xSemaphoreTake(s_mx, portMAX_DELAY);
    int n = s_n < max ? s_n : max;
    memcpy(out, s_res, n * sizeof(wifi_result_t));
    xSemaphoreGive(s_mx);
    if (scanning) *scanning = s_scanning;
    return n;
}
