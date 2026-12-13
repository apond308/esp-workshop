#pragma once
#include <stdbool.h>
#include "driver/i2c_master.h"

typedef struct {
    bool bmp_ok, imu_ok;
    float temp_c, press_hpa, alt_m;     // BMP280
    float ax, ay, az;                   // g
    float gx, gy, gz;                   // deg/s
    float imu_temp_c;
    uint32_t shake_count;               // increments on each detected shake
} sensor_data_t;

// Probes the bus, logs what it finds (to verify the board page), configures both chips and starts the sampling task.
void sensors_start(i2c_master_bus_handle_t bus);
void sensors_get(sensor_data_t *out);
