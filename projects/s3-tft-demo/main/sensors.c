#include "sensors.h"
#include <math.h>
#include <string.h>
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

static const char *TAG = "sensors";
#define TMO 100

static i2c_master_dev_handle_t s_bmp, s_imu;
static sensor_data_t s_data;
static SemaphoreHandle_t s_mx;

static esp_err_t add_dev(i2c_master_bus_handle_t bus, uint8_t addr, i2c_master_dev_handle_t *dev)
{
    i2c_device_config_t c = {.dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = addr, .scl_speed_hz = 400000};
    return i2c_master_bus_add_device(bus, &c, dev);
}
static esp_err_t rd(i2c_master_dev_handle_t d, uint8_t reg, uint8_t *buf, size_t n)
{
    return i2c_master_transmit_receive(d, &reg, 1, buf, n, TMO);
}
static esp_err_t wr(i2c_master_dev_handle_t d, uint8_t reg, uint8_t v)
{
    uint8_t b[2] = {reg, v};
    return i2c_master_transmit(d, b, 2, TMO);
}

// ---- BMP280 (datasheet floating-point compensation) ----
static struct { uint16_t T1; int16_t T2, T3; uint16_t P1; int16_t P2, P3, P4, P5, P6, P7, P8, P9; } c;

static bool bmp_init(i2c_master_bus_handle_t bus)
{
    for (uint8_t a = 0x76; a <= 0x77; a++) {
        if (i2c_master_probe(bus, a, TMO) != ESP_OK) continue;
        i2c_master_dev_handle_t d;
        if (add_dev(bus, a, &d) != ESP_OK) continue;
        uint8_t id = 0;
        rd(d, 0xD0, &id, 1);
        ESP_LOGI(TAG, "I2C 0x%02X answers, chip id 0x%02X%s", a, id, id == 0x58 ? " = BMP280" : "");
        if (id != 0x58) { i2c_master_bus_rm_device(d); continue; }
        uint8_t k[24];
        if (rd(d, 0x88, k, 24) != ESP_OK) return false;
        c.T1 = k[0] | k[1] << 8; c.T2 = k[2] | k[3] << 8; c.T3 = k[4] | k[5] << 8;
        c.P1 = k[6] | k[7] << 8; c.P2 = k[8] | k[9] << 8; c.P3 = k[10] | k[11] << 8;
        c.P4 = k[12] | k[13] << 8; c.P5 = k[14] | k[15] << 8; c.P6 = k[16] | k[17] << 8;
        c.P7 = k[18] | k[19] << 8; c.P8 = k[20] | k[21] << 8; c.P9 = k[22] | k[23] << 8;
        wr(d, 0xE0, 0xB6);                 // soft reset
        vTaskDelay(pdMS_TO_TICKS(10));
        wr(d, 0xF5, 0x10);                 // IIR filter x4
        wr(d, 0xF4, 0x57);                 // temp x2, pressure x16, normal mode
        s_bmp = d;
        return true;
    }
    return false;
}

static void bmp_read(float *t_c, float *p_hpa)
{
    uint8_t r[6];
    if (rd(s_bmp, 0xF7, r, 6) != ESP_OK) return;
    double adc_p = (r[0] << 12 | r[1] << 4 | r[2] >> 4), adc_t = (r[3] << 12 | r[4] << 4 | r[5] >> 4);
    double v1 = (adc_t / 16384.0 - c.T1 / 1024.0) * c.T2;
    double v2 = pow(adc_t / 131072.0 - c.T1 / 8192.0, 2) * c.T3;
    double tf = v1 + v2;
    *t_c = (float)(tf / 5120.0);
    v1 = tf / 2.0 - 64000.0;
    v2 = v1 * v1 * c.P6 / 32768.0;
    v2 += v1 * c.P5 * 2.0;
    v2 = v2 / 4.0 + c.P4 * 65536.0;
    v1 = (c.P3 * v1 * v1 / 524288.0 + c.P2 * v1) / 524288.0;
    v1 = (1.0 + v1 / 32768.0) * c.P1;
    if (v1 == 0) return;
    double p = 1048576.0 - adc_p;
    p = (p - v2 / 4096.0) * 6250.0 / v1;
    v1 = c.P9 * p * p / 2147483648.0;
    v2 = p * c.P8 / 32768.0;
    p += (v1 + v2 + c.P7) / 16.0;
    *p_hpa = (float)(p / 100.0);
}

// ---- QMI8658C ----
static bool imu_init(i2c_master_bus_handle_t bus)
{
    for (uint8_t a = 0x6A; a <= 0x6B; a++) {
        if (i2c_master_probe(bus, a, TMO) != ESP_OK) continue;
        i2c_master_dev_handle_t d;
        if (add_dev(bus, a, &d) != ESP_OK) continue;
        uint8_t id = 0;
        rd(d, 0x00, &id, 1);
        ESP_LOGI(TAG, "I2C 0x%02X answers, WHO_AM_I 0x%02X%s", a, id, id == 0x05 ? " = QMI8658" : "");
        if (id != 0x05) { i2c_master_bus_rm_device(d); continue; }
        wr(d, 0x60, 0xB0);                 // soft reset
        vTaskDelay(pdMS_TO_TICKS(20));
        wr(d, 0x02, 0x40);                 // auto-increment reads, little-endian
        wr(d, 0x03, 0x15);                 // accel +-4 g, 250 Hz
        wr(d, 0x04, 0x45);                 // gyro +-256 dps, 250 Hz
        wr(d, 0x08, 0x03);                 // enable accel + gyro
        s_imu = d;
        return true;
    }
    return false;
}

static void imu_read(sensor_data_t *s)
{
    uint8_t r[14];
    if (rd(s_imu, 0x33, r, 14) != ESP_OK) return;
    int16_t v[7];
    for (int i = 0; i < 7; i++) v[i] = (int16_t)(r[2 * i] | r[2 * i + 1] << 8);
    s->imu_temp_c = v[0] / 256.0f;
    s->ax = v[1] / 8192.0f; s->ay = v[2] / 8192.0f; s->az = v[3] / 8192.0f;
    s->gx = v[4] / 128.0f;  s->gy = v[5] / 128.0f;  s->gz = v[6] / 128.0f;
}

static void task(void *arg)
{
    int tick = 0;
    int64_t last_shake = 0;
    while (true) {
        sensor_data_t s;
        xSemaphoreTake(s_mx, portMAX_DELAY);
        s = s_data;
        xSemaphoreGive(s_mx);
        if (s.imu_ok) {
            imu_read(&s);
            float mag = sqrtf(s.ax * s.ax + s.ay * s.ay + s.az * s.az);
            int64_t now = esp_timer_get_time();
            if (mag > 2.2f && now - last_shake > 500000) { s.shake_count++; last_shake = now; }
        }
        if (s.bmp_ok && tick % 5 == 0) {
            bmp_read(&s.temp_c, &s.press_hpa);
            s.alt_m = 44330.0f * (1.0f - powf(s.press_hpa / 1013.25f, 0.1903f));
        }
        xSemaphoreTake(s_mx, portMAX_DELAY);
        s_data = s;
        xSemaphoreGive(s_mx);
        tick++;
        vTaskDelay(pdMS_TO_TICKS(40));
    }
}

void sensors_start(i2c_master_bus_handle_t bus)
{
    s_mx = xSemaphoreCreateMutex();
    ESP_LOGI(TAG, "scanning I2C bus (SDA 42, SCL 41)...");
    for (uint8_t a = 0x08; a < 0x78; a++)
        if (i2c_master_probe(bus, a, 20) == ESP_OK) ESP_LOGI(TAG, "  found device at 0x%02X", a);
    s_data.bmp_ok = bmp_init(bus);
    s_data.imu_ok = imu_init(bus);
    ESP_LOGI(TAG, "BMP280 %s, QMI8658C %s", s_data.bmp_ok ? "OK" : "NOT FOUND", s_data.imu_ok ? "OK" : "NOT FOUND");
    xTaskCreate(task, "sensors", 4096, NULL, 5, NULL);
}

void sensors_get(sensor_data_t *out)
{
    xSemaphoreTake(s_mx, portMAX_DELAY);
    *out = s_data;
    xSemaphoreGive(s_mx);
}
