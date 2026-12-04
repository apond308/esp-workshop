// SPDX-License-Identifier: MIT
#include "ap33772s.h"

#include <string.h>
#include "esp_check.h"
#include "esp_log.h"

static const char *TAG = "ap33772s";
static i2c_master_dev_handle_t s_dev;

#define XFER_TIMEOUT_MS 20

esp_err_t ap_init(i2c_master_bus_handle_t bus)
{
    const i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = AP_ADDR,
        .scl_speed_hz = 100000,  // plan: 100 kHz until the short wiring is proven
    };
    return i2c_master_bus_add_device(bus, &cfg, &s_dev);
}

esp_err_t ap_read(uint8_t reg, uint8_t *buf, size_t len)
{
    return i2c_master_transmit_receive(s_dev, &reg, 1, buf, len, XFER_TIMEOUT_MS);
}

esp_err_t ap_write(uint8_t reg, const uint8_t *buf, size_t len)
{
    uint8_t tx[8];
    if (len > sizeof(tx) - 1) {
        return ESP_ERR_INVALID_SIZE;
    }
    tx[0] = reg;
    memcpy(&tx[1], buf, len);
    return i2c_master_transmit(s_dev, tx, len + 1, XFER_TIMEOUT_MS);
}

esp_err_t ap_read_u8(uint8_t reg, uint8_t *out) { return ap_read(reg, out, 1); }
esp_err_t ap_write_u8(uint8_t reg, uint8_t v) { return ap_write(reg, &v, 1); }

// PDO current field: 0 = below 1.25 A, 1..13 = 1.25 A + 0.25 A steps, 14 = 4.5-4.99 A, 15 = 5 A or more.
uint32_t ap_code_to_ma(uint8_t code)
{
    if (code == 0) {
        return 1000;
    }
    if (code >= 15) {
        return 5000;
    }
    if (code == 14) {
        return 4500;
    }
    return 1250 + (code - 1) * 250;
}

uint8_t ap_ma_to_code(uint32_t ma)
{
    if (ma >= 5000) {
        return 15;
    }
    if (ma < 1250) {
        return 0;
    }
    uint32_t c = (ma - 1250) / 250 + 1;
    return c > 14 ? 14 : (uint8_t)c;
}

const char *ap_kind_name(pdo_kind_t k)
{
    switch (k) {
    case PDO_FIXED: return "fixed";
    case PDO_PPS: return "pps";
    case PDO_AVS: return "avs";
    default: return "none";
    }
}

esp_err_t ap_read_pdos(pdo_t out[AP_MAX_PDO], int *count)
{
    uint8_t buf[AP_MAX_PDO * 2];
    ESP_RETURN_ON_ERROR(ap_read(AP_REG_SRCPDO, buf, sizeof(buf)), TAG, "read SRCPDO");
    int n = 0;
    for (int i = 0; i < AP_MAX_PDO; i++) {
        uint16_t raw = buf[2 * i] | (buf[2 * i + 1] << 8);
        bool epr = i >= 7;  // PDO8..13 are EPR
        pdo_t *p = &out[i];
        memset(p, 0, sizeof(*p));
        p->index = i + 1;
        p->raw = raw;
        if (raw == 0) {
            continue;
        }
        bool augmented = raw & (1u << 14);
        uint32_t vmax = (raw & 0xFF) * (epr ? 200 : 100);
        uint8_t vmin_code = (raw >> 8) & 0x3;
        p->max_ma = ap_code_to_ma((raw >> 10) & 0xF);
        p->max_mv = vmax;
        if (!augmented) {
            p->kind = PDO_FIXED;
            p->min_mv = vmax;
        } else if (!epr) {
            p->kind = PDO_PPS;
            p->min_mv = vmin_code == 1 ? 3300 : 5000;  // 2 = "3.3 V < min <= 5 V": assume 5 V to stay safe
        } else {
            p->kind = PDO_AVS;
            p->min_mv = vmin_code == 1 ? 15000 : 20000;
        }
        n++;
    }
    *count = n;
    return ESP_OK;
}

esp_err_t ap_set_output(bool on)
{
    // SYSTEM[1:0] VOUT control: 01 = force off, 10 = force on (values from CentyLab's setOutput()).
    return ap_write_u8(AP_REG_SYSTEM, on ? 0x12 : 0x11);
}

esp_err_t ap_request(const pdo_t *p, uint32_t mv, uint32_t ma)
{
    if (p == NULL || p->kind == PDO_NONE) {
        return ESP_ERR_INVALID_ARG;
    }
    uint8_t cur = ap_ma_to_code(ma);
    uint8_t cur_max = (p->raw >> 10) & 0xF;
    if (cur > cur_max) {
        cur = cur_max;
    }
    uint8_t vsel = 0;
    if (p->kind == PDO_PPS || p->kind == PDO_AVS) {
        if (mv < p->min_mv || mv > p->max_mv) {
            return ESP_ERR_INVALID_ARG;
        }
        vsel = (uint8_t)(mv / (p->kind == PDO_AVS ? 200 : 100));
    }
    uint16_t word = ((uint16_t)p->index << 12) | ((uint16_t)cur << 8) | vsel;
    uint8_t b[2] = {word & 0xFF, word >> 8};
    ESP_LOGI(TAG, "request PDO%d (%s) %" PRIu32 " mV, current code %d (word 0x%04x)", p->index,
             ap_kind_name(p->kind), p->kind == PDO_FIXED ? p->max_mv : mv, cur, word);
    return ap_write(AP_REG_PD_REQMSG, b, 2);
}

esp_err_t ap_read_vi(uint32_t *mv, uint32_t *ma)
{
    uint8_t v[2], i;
    ESP_RETURN_ON_ERROR(ap_read(AP_REG_VOLTAGE, v, 2), TAG, "voltage");
    ESP_RETURN_ON_ERROR(ap_read(AP_REG_CURRENT, &i, 1), TAG, "current");
    *mv = (uint32_t)(v[0] | (v[1] << 8)) * 80;
    *ma = (uint32_t)i * 24;
    return ESP_OK;
}

esp_err_t ap_read_slow(ap_meas_t *m)
{
    uint8_t t, vr[2], ir[2];
    ESP_RETURN_ON_ERROR(ap_read(AP_REG_TEMP, &t, 1), TAG, "temp");
    ESP_RETURN_ON_ERROR(ap_read(AP_REG_VREQ, vr, 2), TAG, "vreq");
    ESP_RETURN_ON_ERROR(ap_read(AP_REG_IREQ, ir, 2), TAG, "ireq");
    m->temp_c = t;
    m->vreq_mv = (uint32_t)(vr[0] | (vr[1] << 8)) * 50;
    m->ireq_ma = (uint32_t)(ir[0] | (ir[1] << 8)) * 10;
    return ESP_OK;
}
