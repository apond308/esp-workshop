// UI: four pages on a 240x135 screen. BOOT short press = next page, long press = backlight level.
#include "ui.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include "board.h"
#include "esp_heap_caps.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "driver/temperature_sensor.h"
#include "sensors.h"
#include "wifi_scan.h"

static const char *TAG = "ui";

#define C_BG     lv_color_hex(0x0B0F1A)
#define C_PANEL  lv_color_hex(0x151C2C)
#define C_TEXT   lv_color_hex(0xE5E7EB)
#define C_MUTED  lv_color_hex(0x94A3B8)
#define C_ACCENT lv_color_hex(0x38BDF8)
#define C_WARM   lv_color_hex(0xFB923C)
#define C_GOOD   lv_color_hex(0x4ADE80)
#define C_BAD    lv_color_hex(0xF87171)

enum { PG_ENV, PG_MOTION, PG_SYS, PG_WIFI, PG_COUNT };
static const char *TITLES[PG_COUNT] = {"ENVIRONMENT  BMP280", "MOTION  QMI8658C", "SYSTEM  ESP32-S3", "WI-FI SCAN"};

static lv_obj_t *s_page[PG_COUNT];
static lv_obj_t *s_title, *s_dots;
static int s_cur;
static int s_bright_idx = 0;
static const int BRIGHT[] = {100, 55, 20};
static temperature_sensor_handle_t s_tsens;

// page widgets
static lv_obj_t *e_temp, *e_press, *e_alt, *e_chart, *e_hint;
static lv_chart_series_t *e_ser;
static lv_obj_t *m_box, *m_bubble, *m_acc, *m_gyr, *m_misc, *m_shake;
static lv_obj_t *y_lbl;
static lv_obj_t *w_ssid[WIFI_MAX_RESULTS], *w_rssi[WIFI_MAX_RESULTS], *w_stat;

// LVGL's own printf has no float / 64-bit support, so format with libc and hand LVGL the finished string.
static void set_fmt(lv_obj_t *l, const char *fmt, ...)
{
    char b[160];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof(b), fmt, ap);
    va_end(ap);
    lv_label_set_text(l, b);
}

static lv_obj_t *mk_label(lv_obj_t *parent, const lv_font_t *f, lv_color_t col, int x, int y)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, col, 0);
    lv_obj_set_pos(l, x, y);
    lv_label_set_text(l, "");
    return l;
}

static lv_obj_t *mk_page(lv_obj_t *scr)
{
    lv_obj_t *p = lv_obj_create(scr);
    lv_obj_remove_style_all(p);
    lv_obj_set_size(p, LCD_W, LCD_H - 20);
    lv_obj_set_pos(p, 0, 20);
    lv_obj_add_flag(p, LV_OBJ_FLAG_HIDDEN);
    return p;
}

static void show_page(int n)
{
    s_cur = (n + PG_COUNT) % PG_COUNT;
    for (int i = 0; i < PG_COUNT; i++) {
        if (i == s_cur) lv_obj_remove_flag(s_page[i], LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_page[i], LV_OBJ_FLAG_HIDDEN);
    }
    lv_label_set_text(s_title, TITLES[s_cur]);
    set_fmt(s_dots, "%d/%d", s_cur + 1, PG_COUNT);
    wifi_scan_set_active(s_cur == PG_WIFI);
}

static uint16_t clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

// ---------------------------------------------------------------- page updates
static void upd_env(const sensor_data_t *s)
{
    if (!s->bmp_ok) { lv_label_set_text(e_temp, "no BMP280"); return; }
    set_fmt(e_temp, "%.1f" "\xC2\xB0" "C", s->temp_c);
    set_fmt(e_press, "%.1f hPa", s->press_hpa);
    set_fmt(e_alt, "~%.0f m  (%.1f" "\xC2\xB0" "F)", s->alt_m, s->temp_c * 9 / 5 + 32);
}

static void env_chart_push(const sensor_data_t *s)
{
    if (!s->bmp_ok) return;
    static float lo = 1000, hi = -1000;
    lv_chart_set_next_value(e_chart, e_ser, (int32_t)(s->temp_c * 10));
    const int32_t *y = lv_chart_get_series_y_array(e_chart, e_ser);
    int32_t mn = 100000, mx = -100000;
    for (int i = 0; i < 60; i++) { if (y[i] == LV_CHART_POINT_NONE) continue; if (y[i] < mn) mn = y[i]; if (y[i] > mx) mx = y[i]; }
    if (mx - mn < 10) { mx = mn + 10; }
    lv_chart_set_axis_range(e_chart, LV_CHART_AXIS_PRIMARY_Y, mn - 2, mx + 2);
    (void)lo; (void)hi;
}

static void upd_motion(const sensor_data_t *s)
{
    if (!s->imu_ok) { lv_label_set_text(m_acc, "no QMI8658C"); return; }
    // bubble: the screen's X/Y axes depend on the mounting; sign chosen so the bubble rolls "uphill" like a spirit level
    float bx = clampf(-s->ay, -1, 1), by = clampf(-s->ax, -1, 1);
    lv_obj_set_pos(m_bubble, 50 + (int)(bx * 38) - 9, 50 + (int)(by * 38) - 9);
    set_fmt(m_acc, "Accel g\nX %+.2f\nY %+.2f\nZ %+.2f", s->ax, s->ay, s->az);
    set_fmt(m_gyr, "Gyro \xC2\xB0/s\n%+.0f\n%+.0f\n%+.0f", s->gx, s->gy, s->gz);
    set_fmt(m_misc, "IMU %.1f" "\xC2\xB0" "C", s->imu_temp_c);
    set_fmt(m_shake, "shakes: %lu", (unsigned long)s->shake_count);
}

static void upd_sys(void)
{
    esp_chip_info_t ci; esp_chip_info(&ci);
    uint32_t flash = 0; esp_flash_get_size(NULL, &flash);
    float t = 0; if (s_tsens) temperature_sensor_get_celsius(s_tsens, &t);
    size_t ps_f = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    set_fmt(y_lbl,
        "rev v%d.%d, %d cores, 240 MHz\n"
        "Flash %lu MB   PSRAM %u KB free\n"
        "Heap %u KB free (min %u)\n"
        "Die %.0f\xC2\xB0" "C   Up %llu s\n"
        "Backlight %d%%",
        ci.revision / 100, ci.revision % 100, ci.cores, (unsigned long)(flash >> 20),
        (unsigned)(ps_f >> 10),
        (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) >> 10),
        (unsigned)(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) >> 10),
        t, (unsigned long long)(esp_timer_get_time() / 1000000), BRIGHT[s_bright_idx]);
}

static void upd_wifi(void)
{
    wifi_result_t r[WIFI_MAX_RESULTS];
    bool scanning = false;
    int n = wifi_scan_get(r, WIFI_MAX_RESULTS, &scanning);
    for (int i = 0; i < WIFI_MAX_RESULTS; i++) {
        if (i < n) {
            set_fmt(w_ssid[i], "%s%s", r[i].open ? LV_SYMBOL_WARNING " " : "", r[i].ssid[0] ? r[i].ssid : "(hidden)");
            set_fmt(w_rssi[i], "%d", r[i].rssi);
            lv_obj_set_style_text_color(w_rssi[i], r[i].rssi > -60 ? C_GOOD : (r[i].rssi > -75 ? C_WARM : C_BAD), 0);
        } else {
            lv_label_set_text(w_ssid[i], "");
            lv_label_set_text(w_rssi[i], "");
        }
    }
    lv_label_set_text(w_stat, scanning ? "scanning..." : (n ? "" : "no networks"));
}

// ---------------------------------------------------------------- NeoPixel + red LED effects
static int64_t s_flash_until;
static uint32_t s_last_shake;

static void update_leds(const sensor_data_t *s)
{
    int64_t now = esp_timer_get_time();
    if (s->shake_count != s_last_shake) { s_last_shake = s->shake_count; s_flash_until = now + 200000; }
    if (now < s_flash_until) { board_neopixel_rgb(80, 80, 80); board_red_led(true); return; }
    board_red_led(false);
    switch (s_cur) {
    case PG_ENV: {   // blue (cold) -> red (hot) across 0..35 C
        float f = clampf(s->temp_c, 0, 35) / 35.0f;
        board_neopixel_hsv((uint16_t)(240 * (1 - f)), 255, 25);
        break;
    }
    case PG_MOTION: {  // hue follows tilt direction, brightness follows tilt amount
        float m = clampf(sqrtf(s->ax * s->ax + s->ay * s->ay), 0, 1);
        float ang = atan2f(s->ay, s->ax) * 57.2958f + 180;
        board_neopixel_hsv((uint16_t)ang, 255, (uint8_t)(4 + 50 * m));
        break;
    }
    case PG_SYS: {   // slow teal breathing
        float b = 0.5f + 0.5f * sinf(now / 1e6f * 2.0f);
        board_neopixel_hsv(175, 255, (uint8_t)(3 + 30 * b));
        break;
    }
    default: board_neopixel_hsv(s_cur == PG_WIFI ? 120 : 0, 255, 15); break;
    }
}

static void tick(lv_timer_t *t)
{
    static int n;
    sensor_data_t s;
    sensors_get(&s);
    if (n++ % 20 == 0) env_chart_push(&s);     // ~1 sample/s into the chart
    switch (s_cur) {
    case PG_ENV: upd_env(&s); break;
    case PG_MOTION: upd_motion(&s); break;
    case PG_SYS: if (n % 10 == 0) upd_sys(); break;
    case PG_WIFI: if (n % 5 == 0) upd_wifi(); break;
    }
    update_leds(&s);
}

// ---------------------------------------------------------------- build
static void build_env(lv_obj_t *p)
{
    e_temp = mk_label(p, &lv_font_montserrat_48, C_TEXT, 8, 2);
    e_press = mk_label(p, &lv_font_montserrat_20, C_ACCENT, 8, 62);
    e_alt = mk_label(p, &lv_font_montserrat_14, C_MUTED, 8, 90);
    e_chart = lv_chart_create(p);
    lv_obj_set_size(e_chart, 104, 84);
    lv_obj_set_pos(e_chart, 130, 4);
    lv_obj_set_style_bg_color(e_chart, C_PANEL, 0);
    lv_obj_set_style_border_width(e_chart, 0, 0);
    lv_obj_set_style_pad_all(e_chart, 4, 0);
    lv_obj_set_style_line_color(e_chart, lv_color_hex(0x243049), LV_PART_MAIN);
    lv_chart_set_type(e_chart, LV_CHART_TYPE_LINE);
    lv_chart_set_point_count(e_chart, 60);
    lv_chart_set_div_line_count(e_chart, 3, 0);
    lv_obj_set_style_size(e_chart, 0, 0, LV_PART_INDICATOR);
    e_ser = lv_chart_add_series(e_chart, C_WARM, LV_CHART_AXIS_PRIMARY_Y);
    lv_chart_set_all_value(e_chart, e_ser, LV_CHART_POINT_NONE);
    e_hint = mk_label(p, &lv_font_montserrat_14, C_MUTED, 130, 92);
    lv_label_set_text(e_hint, "temp, last 60 s");
}

static void build_motion(lv_obj_t *p)
{
    m_box = lv_obj_create(p);
    lv_obj_set_size(m_box, 100, 100);
    lv_obj_set_pos(m_box, 6, 2);
    lv_obj_set_style_bg_color(m_box, C_PANEL, 0);
    lv_obj_set_style_border_color(m_box, lv_color_hex(0x334155), 0);
    lv_obj_set_style_radius(m_box, 50, 0);
    lv_obj_set_style_pad_all(m_box, 0, 0);
    lv_obj_remove_flag(m_box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *h = lv_obj_create(m_box);
    lv_obj_remove_style_all(h); lv_obj_set_size(h, 100, 1); lv_obj_set_pos(h, 0, 49);
    lv_obj_set_style_bg_opa(h, LV_OPA_COVER, 0); lv_obj_set_style_bg_color(h, lv_color_hex(0x334155), 0);
    lv_obj_t *v = lv_obj_create(m_box);
    lv_obj_remove_style_all(v); lv_obj_set_size(v, 1, 100); lv_obj_set_pos(v, 49, 0);
    lv_obj_set_style_bg_opa(v, LV_OPA_COVER, 0); lv_obj_set_style_bg_color(v, lv_color_hex(0x334155), 0);
    m_bubble = lv_obj_create(m_box);
    lv_obj_remove_style_all(m_bubble);
    lv_obj_set_size(m_bubble, 18, 18);
    lv_obj_set_style_radius(m_bubble, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(m_bubble, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(m_bubble, C_GOOD, 0);
    lv_obj_set_pos(m_bubble, 41, 41);
    m_acc = mk_label(p, &lv_font_montserrat_14, C_ACCENT, 118, 0);
    m_gyr = mk_label(p, &lv_font_montserrat_14, C_WARM, 182, 0);
    m_misc = mk_label(p, &lv_font_montserrat_14, C_MUTED, 118, 82);
    m_shake = mk_label(p, &lv_font_montserrat_14, C_MUTED, 118, 98);
}

static void build_sys(lv_obj_t *p) { y_lbl = mk_label(p, &lv_font_montserrat_14, C_TEXT, 8, 4); lv_obj_set_style_text_line_space(y_lbl, 6, 0); }

static void build_wifi(lv_obj_t *p)
{
    for (int i = 0; i < WIFI_MAX_RESULTS; i++) {
        w_ssid[i] = mk_label(p, &lv_font_montserrat_14, C_TEXT, 8, 2 + i * 18);
        lv_obj_set_width(w_ssid[i], 180);
        lv_label_set_long_mode(w_ssid[i], LV_LABEL_LONG_DOT);
        w_rssi[i] = mk_label(p, &lv_font_montserrat_14, C_GOOD, 200, 2 + i * 18);
    }
    w_stat = mk_label(p, &lv_font_montserrat_14, C_MUTED, 8, 2 + WIFI_MAX_RESULTS * 18);
}

void ui_init(lv_display_t *disp)
{
    temperature_sensor_config_t tc = TEMPERATURE_SENSOR_CONFIG_DEFAULT(-10, 80);
    if (temperature_sensor_install(&tc, &s_tsens) == ESP_OK) temperature_sensor_enable(s_tsens);

    lv_obj_t *scr = lv_display_get_screen_active(disp);
    lv_obj_set_style_bg_color(scr, C_BG, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    s_title = mk_label(scr, &lv_font_montserrat_14, C_ACCENT, 6, 1);
    s_dots = mk_label(scr, &lv_font_montserrat_14, C_MUTED, 176, 1);
    lv_obj_set_width(s_dots, 60);
    lv_obj_set_style_text_align(s_dots, LV_TEXT_ALIGN_RIGHT, 0);
    for (int i = 0; i < PG_COUNT; i++) s_page[i] = mk_page(scr);
    build_env(s_page[PG_ENV]);
    build_motion(s_page[PG_MOTION]);
    build_sys(s_page[PG_SYS]);
    build_wifi(s_page[PG_WIFI]);
    show_page(PG_ENV);
    lv_timer_create(tick, 50, NULL);
}

void ui_next_page(void)
{
    if (lvgl_port_lock(100)) { show_page(s_cur + 1); lvgl_port_unlock(); }
    ESP_LOGI(TAG, "page -> %s", TITLES[s_cur]);
}

void ui_cycle_brightness(void)
{
    s_bright_idx = (s_bright_idx + 1) % (sizeof(BRIGHT) / sizeof(BRIGHT[0]));
    board_backlight(BRIGHT[s_bright_idx]);
    ESP_LOGI(TAG, "backlight %d%%", BRIGHT[s_bright_idx]);
}
