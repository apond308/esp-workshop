// SPDX-License-Identifier: MIT
// Supply control: owns the I2C bus and the AP33772S. Everything else talks to it through these calls.
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "ap33772s.h"
#include "driver/i2c_master.h"

typedef enum {
    TRIP_NONE = 0,
    TRIP_SW_OCP,     // firmware: current above the limit for ~60 ms
    TRIP_SW_OTP,     // firmware: board temperature >= SUPPLY_TRIP_TEMP_C
    TRIP_CHIP_OCP,   // AP33772S hardware OCP
    TRIP_CHIP_OVP,
    TRIP_CHIP_UVP,
    TRIP_CHIP_OTP,
    TRIP_CHARGER,    // charger changed or vanished while the output was on
    TRIP_I2C,        // lost contact with the AP33772S while the output was on
} trip_t;

typedef enum { MODE_NONE = 0, MODE_LEGACY, MODE_FIXED, MODE_PPS, MODE_AVS } supply_mode_t;

typedef struct {
    bool chip_ok;         // AP33772S answering
    bool output_on;
    supply_mode_t mode;   // best capability of the charger (PPS beats AVS beats fixed)
    trip_t trip;          // latched until cleared or the output is turned on again
    pdo_t pdos[AP_MAX_PDO];
    int npdo;
    int sel_index;        // PDO currently requested (1-based), 0 = none
    uint32_t set_mv;      // requested voltage (PPS/AVS) or the fixed PDO's voltage
    uint32_t limit_ma;    // software + chip current limit
    uint32_t mv, ma;      // live output (ma has the learned zero offset removed)
    uint32_t ma_raw;      // CURRENT register as read
    uint32_t zero_ma;     // learned offset
    int temp_c;
    uint32_t vreq_mv, ireq_ma;
    uint8_t opmode;
    uint8_t pdconfig;     // chip's PDCONFIG register (bit 0 = EPR enabled in the chip)
    bool epr_allowed;     // firmware lock for EPR (28 V+) profiles; off at every boot
    uint32_t i2c_errors;
} supply_state_t;

#define SUPPLY_TRIP_TEMP_C 80
#define SUPPLY_DEFAULT_LIMIT_MA 5000

// Forces the output off as early as possible, then starts the control task.
esp_err_t supply_start(i2c_master_bus_handle_t bus);
void supply_get(supply_state_t *out);

// Commands are queued and applied by the control task. Return ESP_ERR_INVALID_ARG on bad values.
esp_err_t supply_set(int pdo_index, uint32_t mv, uint32_t limit_ma);
esp_err_t supply_output(bool on);
// Unlocks/locks the EPR profiles (PDO8-13: 28 V and up). Locking while one is selected switches the output off
// and goes back to 5 V.
esp_err_t supply_allow_epr(bool on);

#define SUPPLY_FIRST_EPR_PDO 8

const char *supply_trip_name(trip_t t);
const char *supply_mode_name(supply_mode_t m);
