// s3-tft-demo: showcase for the TENSTAR TS-ESP32-S3 1.14" TFT board.
// ST7789 display (LVGL), BMP280, QMI8658C, WS2812 NeoPixel, red LED, BOOT button, PSRAM, Wi-Fi scan.
// BOOT: short press = next page, long press = backlight level. Shake the board to flash the LEDs.

#include <inttypes.h>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "board.h"
#include "sensors.h"
#include "ui.h"
#include "wifi_scan.h"

static const char *TAG = "main";

static void button_task(void *arg)
{
    while (true) {
        if (board_button_pressed()) {
            int64_t t0 = esp_timer_get_time();
            bool longp = false;
            while (board_button_pressed()) {
                vTaskDelay(pdMS_TO_TICKS(10));
                if (!longp && esp_timer_get_time() - t0 > 700000) { longp = true; ui_cycle_brightness(); }
            }
            if (!longp && esp_timer_get_time() - t0 > 30000) ui_next_page();
            vTaskDelay(pdMS_TO_TICKS(30));
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void app_main(void)
{
    esp_err_t e = nvs_flash_init();
    if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) { ESP_ERROR_CHECK(nvs_flash_erase()); e = nvs_flash_init(); }
    ESP_ERROR_CHECK(e);

    i2c_master_bus_handle_t i2c;
    ESP_ERROR_CHECK(board_init(&i2c));

    esp_lcd_panel_io_handle_t io;
    esp_lcd_panel_handle_t panel;
    ESP_ERROR_CHECK(board_display_init(&io, &panel));

    const lvgl_port_cfg_t lcfg = ESP_LVGL_PORT_INIT_CONFIG();
    ESP_ERROR_CHECK(lvgl_port_init(&lcfg));
    const lvgl_port_display_cfg_t dcfg = {
        .io_handle = io, .panel_handle = panel,
        .buffer_size = LCD_W * 40, .double_buffer = true,
        .hres = LCD_W, .vres = LCD_H,
        .monochrome = false,
        .color_format = LV_COLOR_FORMAT_RGB565,
        .rotation = {.swap_xy = true, .mirror_x = false, .mirror_y = true},  // landscape; the port applies this to the panel (it overrides board_display_init)
        .flags = {.buff_dma = true, .swap_bytes = true},
    };
    lv_display_t *disp = lvgl_port_add_disp(&dcfg);
    ESP_ERROR_CHECK(disp ? ESP_OK : ESP_FAIL);

    sensors_start(i2c);
    wifi_scan_start();

    lvgl_port_lock(0);
    ui_init(disp);
    lvgl_port_unlock();
    vTaskDelay(pdMS_TO_TICKS(150));      // let the first frame reach the glass before the backlight comes up
    board_backlight(100);
    xTaskCreate(button_task, "button", 3072, NULL, 4, NULL);
    ESP_LOGI(TAG, "ui up: BOOT = next page (short) / backlight (long)");

    while (true) {
        sensor_data_t s;
        sensors_get(&s);
        ESP_LOGI(TAG, "alive: %.1fC %.1fhPa acc %+.2f %+.2f %+.2f g, heap %" PRIu32 " B, psram %u KB free",
                 s.temp_c, s.press_hpa, s.ax, s.ay, s.az, esp_get_free_heap_size(),
                 (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) >> 10));
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}
