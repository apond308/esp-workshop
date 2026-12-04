// SPDX-License-Identifier: MIT
// Driver for the Diodes AP33772S USB PD 3.1 sink controller (I2C address 0x52).
// Register map from the AP33772S datasheet (DS46176 Rev. 6-2) and CentyLab's AP33772S-Cpp library.
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "driver/i2c_master.h"
#include "esp_err.h"

#define AP_ADDR 0x52

enum {
    AP_REG_STATUS = 0x01,  // read-clear
    AP_REG_MASK = 0x02,
    AP_REG_OPMODE = 0x03,
    AP_REG_CONFIG = 0x04,
    AP_REG_PDCONFIG = 0x05,
    AP_REG_SYSTEM = 0x06,
    AP_REG_VOLTAGE = 0x11,  // 2 bytes, 80 mV/LSB
    AP_REG_CURRENT = 0x12,  // 1 byte, 24 mA/LSB
    AP_REG_TEMP = 0x13,     // 1 byte, 1 C/LSB
    AP_REG_VREQ = 0x14,     // 2 bytes, 50 mV/LSB
    AP_REG_IREQ = 0x15,     // 2 bytes, 10 mA/LSB
    AP_REG_VSELMIN = 0x16,
    AP_REG_UVPTHR = 0x17,
    AP_REG_OVPTHR = 0x18,
    AP_REG_OCPTHR = 0x19,  // 50 mA/LSB, trips at 110 % after 30 ms; 0 = 110 % of the PDO's max
    AP_REG_OTPTHR = 0x1A,
    AP_REG_DRTHR = 0x1B,
    AP_REG_SRCPDO = 0x20,  // 26 bytes: PDO1..PDO13, 2 bytes each, little endian
    AP_REG_PD_REQMSG = 0x31,
    AP_REG_PD_CMDMSG = 0x32,
    AP_REG_PD_MSGRLT = 0x33,
};

// STATUS bits
#define AP_ST_STARTED 0x01
#define AP_ST_READY 0x02
#define AP_ST_NEWPDO 0x04
#define AP_ST_UVP 0x08
#define AP_ST_OVP 0x10
#define AP_ST_OCP 0x20
#define AP_ST_OTP 0x40
#define AP_ST_FAULTS (AP_ST_UVP | AP_ST_OVP | AP_ST_OCP | AP_ST_OTP)

// OPMODE bits
#define AP_OP_LEGACY 0x01
#define AP_OP_PD 0x02
#define AP_OP_DERATING 0x40

#define AP_MAX_PDO 13

typedef enum { PDO_NONE = 0, PDO_FIXED, PDO_PPS, PDO_AVS } pdo_kind_t;

typedef struct {
    pdo_kind_t kind;
    uint8_t index;    // 1-based, as PD_REQMSG wants it
    uint16_t raw;
    uint32_t min_mv;  // fixed: equal to max_mv
    uint32_t max_mv;
    uint32_t max_ma;  // lower bound of the advertised current range
} pdo_t;

typedef struct {
    uint32_t mv;
    uint32_t ma;
    int temp_c;
    uint32_t vreq_mv;
    uint32_t ireq_ma;
} ap_meas_t;

esp_err_t ap_init(i2c_master_bus_handle_t bus);
esp_err_t ap_read(uint8_t reg, uint8_t *buf, size_t len);
esp_err_t ap_write(uint8_t reg, const uint8_t *buf, size_t len);
esp_err_t ap_read_u8(uint8_t reg, uint8_t *out);
esp_err_t ap_write_u8(uint8_t reg, uint8_t v);

// Reads the source's PDO list. `out` gets AP_MAX_PDO entries (kind NONE for empty slots).
esp_err_t ap_read_pdos(pdo_t out[AP_MAX_PDO], int *count);
esp_err_t ap_set_output(bool on);
// Sends a request for PDO `p`. mv is used for PPS/AVS only; ma is the operating current (clamped to the PDO).
esp_err_t ap_request(const pdo_t *p, uint32_t mv, uint32_t ma);
esp_err_t ap_read_vi(uint32_t *mv, uint32_t *ma);
esp_err_t ap_read_slow(ap_meas_t *m);  // temperature, VREQ, IREQ

uint32_t ap_code_to_ma(uint8_t code);
uint8_t ap_ma_to_code(uint32_t ma);
const char *ap_kind_name(pdo_kind_t k);
