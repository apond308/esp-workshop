// SPDX-License-Identifier: MIT
// picopd-supply: ESP32-C3 SuperMini Plus driving a CentyLab PicoPD Pro's AP33772S over I2C,
// with a phone web page for voltage, current limit and output on/off. See ../CLAUDE.md.

#include <inttypes.h>
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "net.h"
#include "nvs_flash.h"
#include "improv.h"
#include "mqtt_ha.h"
#include "settings.h"
#include "variant.h"
#if CONFIG_SUPPLY_LED_RGB
#include "led_strip.h"
#endif
#include "supply.h"

static const char *TAG = "main";

#define PIN_SDA GPIO_NUM_4  // -> PicoPD pin 1 (GP0 / SDA0)
#define PIN_SCL GPIO_NUM_3  // -> PicoPD pin 2 (GP1 / SCL0)
#define PIN_LED GPIO_NUM_8  // SuperMini Plus: WS2812 RGB LED data in (the plain blue LED shares this pin)

typedef struct { uint8_t r, g, b; } rgb_t;
static const rgb_t OFF = {0, 0, 0}, GREEN = {0, 40, 0}, RED = {60, 0, 0}, BLUE = {0, 0, 50},
                   PURPLE = {35, 0, 45}, CYAN = {0, 35, 35}, WHITE = {20, 20, 20};

#if CONFIG_SUPPLY_LED_RGB
static led_strip_handle_t s_strip;

static void led_init(void)
{
    const led_strip_config_t cfg = {
        .strip_gpio_num = PIN_LED,
        .max_leds = 1,
        .led_model = LED_MODEL_WS2812,
        .color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB,
    };
    const led_strip_rmt_config_t rmt = {.clk_src = RMT_CLK_SRC_DEFAULT, .resolution_hz = 10 * 1000 * 1000};
    ESP_ERROR_CHECK(led_strip_new_rmt_device(&cfg, &rmt, &s_strip));
    led_strip_clear(s_strip);
}

static void led_show(rgb_t c)
{
    static rgb_t last = {1, 1, 1};
    if (c.r == last.r && c.g == last.g && c.b == last.b) return;  // only send on change
    last = c;
    led_strip_set_pixel(s_strip, 0, c.r, c.g, c.b);
    led_strip_refresh(s_strip);
}
#else
static void led_init(void)
{
    gpio_config_t led = {.pin_bit_mask = 1ULL << PIN_LED, .mode = GPIO_MODE_OUTPUT};
    ESP_ERROR_CHECK(gpio_config(&led));
}
static void led_show(rgb_t c) { gpio_set_level(PIN_LED, c.r || c.g || c.b); }  // single-colour LED, active-high
#endif

// Status LED, 50 ms steps. Colour says what, pattern says how (the same patterns work on a plain LED):
//   output on: solid green | output off: short white blip every 3 s | tripped: red, 4 Hz blink
//   hotspot mode: blue, 1 Hz blink | no AP33772S: purple double blip every 2 s | OTA update: cyan flicker
static void led_task(void *arg)
{
    uint32_t t = 0;
    while (true) {
        supply_state_t s;
        supply_get(&s);
        rgb_t c = OFF;
        if (net_ota_running()) {
            if ((t % 2) == 0) c = CYAN;
        } else if (s.trip != TRIP_NONE && !s.output_on) {
            if ((t % 5) < 2) c = RED;
        } else if (s.output_on) {
            c = GREEN;
        } else if (!s.chip_ok) {
            uint32_t p = t % 40;
            if (p == 0 || p == 4) c = PURPLE;
        } else if (net_mode() == NET_HOTSPOT) {
            if ((t % 20) < 10) c = BLUE;
        } else if ((t % 60) == 0) {
            c = WHITE;
        }
        led_show(c);
        t++;
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

static i2c_master_bus_handle_t i2c_start(void)
{
    const i2c_master_bus_config_t cfg = {
        .i2c_port = -1,
        .sda_io_num = PIN_SDA,
        .scl_io_num = PIN_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,  // the PicoPD has real pull-ups; these only keep the bus idle-high
    };
    i2c_master_bus_handle_t bus;
    ESP_ERROR_CHECK(i2c_new_master_bus(&cfg, &bus));

    int found = 0;
    for (uint16_t a = 0x08; a < 0x78; a++) {
        if (i2c_master_probe(bus, a, 10) == ESP_OK) {
            ESP_LOGI(TAG, "i2c scan: device at 0x%02x%s", a, a == 0x52 ? " (AP33772S)" : a == 0x3C ? " (OLED)" : "");
            found++;
        }
    }
    ESP_LOGI(TAG, "i2c scan: %d device(s)", found);
#if VARIANT_HAS_OLED
    // Display support is coming soon; for now just confirm the module is wired.
    if (i2c_master_probe(bus, 0x3C, 10) == ESP_OK) {
        ESP_LOGI(TAG, "oled: found at 0x3c (display driver coming soon)");
    } else {
        ESP_LOGW(TAG, "oled: this is an OLED build but nothing answers at 0x3c, check its 4 wires");
    }
#endif
    return bus;
}

void app_main(void)
{
    // Output-off happens inside supply_start(), before Wi-Fi or anything slow.
    i2c_master_bus_handle_t bus = i2c_start();
    ESP_ERROR_CHECK(supply_start(bus));

    const esp_app_desc_t *app = esp_app_get_description();
    ESP_LOGI(TAG, "%s %s [%s] (IDF %s), built %s %s, reset reason %d", app->project_name, app->version, VARIANT_NAME, app->idf_ver,
             app->date, app->time, (int)esp_reset_reason());

    led_init();
    xTaskCreate(led_task, "led", 2048, NULL, 3, NULL);

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    settings_init();

    net_start();
    improv_start();
    mqtt_ha_start();

    // OTA rollback: this image booted and the web server is up, so keep it.
    esp_ota_mark_app_valid_cancel_rollback();

    while (true) {
        ESP_LOGI(TAG, "alive: uptime %" PRId64 " s, free heap %" PRIu32 " B, min free %" PRIu32 " B",
                 esp_timer_get_time() / 1000000, esp_get_free_heap_size(), esp_get_minimum_free_heap_size());
        vTaskDelay(pdMS_TO_TICKS(10000));
    }
}
