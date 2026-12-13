// TENSTAR TS-ESP32-S3 1.14" TFT: pin map (from the seller's pinout; see docs/boards/tenstar-ts-esp32-s3-tft.md).
#pragma once
#include "esp_err.h"
#include "driver/i2c_master.h"
#include "esp_lcd_types.h"

#define PIN_TFT_CS        7
#define PIN_TFT_DC        39
#define PIN_TFT_RST       40
#define PIN_TFT_BL        45
#define PIN_TFT_SCK       36
#define PIN_TFT_MOSI      35
#define PIN_TFT_PWR       21   // TFT_I2C_POWER: powers the display and the I2C sensors
#define PIN_I2C_SDA       42
#define PIN_I2C_SCL       41
#define PIN_IMU_INT1      3
#define PIN_NEOPIXEL      33
#define PIN_NEOPIXEL_PWR  34
#define PIN_RED_LED       13
#define PIN_BUTTON        0    // BOOT

#define LCD_W 240              // landscape
#define LCD_H 135

esp_err_t board_init(i2c_master_bus_handle_t *i2c_out);        // power rails, LEDs, backlight(off), I2C bus
esp_err_t board_display_init(esp_lcd_panel_io_handle_t *io, esp_lcd_panel_handle_t *panel);
void board_backlight(int percent);
void board_neopixel_hsv(uint16_t hue_deg, uint8_t sat, uint8_t val);
void board_neopixel_rgb(uint8_t r, uint8_t g, uint8_t b);
void board_red_led(bool on);
bool board_button_pressed(void);
