# TENSTAR TS-ESP32-S3 (1.14" TFT, BMP280 + QMI8658C)

AliExpress, Tenstar Robot store. A clone of the **Adafruit Feather ESP32-S3 TFT** layout (the seller's Arduino guide
says to select that board). 50.8 x 22.9 mm, 9 g.

✅ = verified on this board (date, how). Facts marked ✅ were verified on the board; the rest come from the seller's listing
images (pinout, TFT_eSPI config, Arduino guide; 2026-12-13) and are unconfirmed.

| Item | Fact | Verified |
|---|---|---|
| Chip / module | ESP32-S3FH4R2: dual-core, 4 MB flash and 2 MB PSRAM in the package (PSRAM is quad, not octal) |  ✅ 2026-12-13 s3-tft-demo boot log: rev v0.2, 4 MB flash (DIO 80 MHz), 2 MB PSRAM found at 80 MHz, quad |
| USB | Native USB-Serial/JTAG on USB-C (GPIO19/20). The port disappears on reset. Download mode: hold BOOT while plugging in, or hold BOOT and tap RST. Press RST after flashing to run the code |  ✅ 2026-12-13: enumerates as 303A:1001 native USB-Serial/JTAG; esp.py flash auto-resets into download mode, no BOOT button needed once an IDF app runs (the seller's preinstalled firmware shows as 239A:811D and does not auto-reset: use BOOT+RST once) |
| Power | USB-C, or a 3.7 V LiPo on the PH2.0-2P port (250 mAh or larger). USB charges the battery. CHG LED: green while charging. EN low turns off the 3.3 V regulator. 3V3 pin gives 500 mA peak | |
| BOOT button | GPIO0 | |
| Red LED | "#13" on the board = GPIO13 (LED_BUILTIN). Also header pin D13 | |
| NeoPixel | GPIO33 data, GPIO34 = NEOPIXEL_POWER (must be driven high to power it) | |
| TFT | 1.14" IPS, 135x240, **ST7789** (the listing says so, and gives a TFT_eSPI config) | |
| TFT pins | CS = GPIO7, DC = GPIO39, RST = GPIO40, BACKLIGHT = GPIO45, TFT_I2C_POWER = GPIO21 (power enable; drive high for the display and, on the Adafruit board, the STEMMA/I2C port) | |
| SPI (shared with header pins) | SCK = GPIO36, MOSI = GPIO35, MISO = GPIO37 | |
| I2C bus | **SDA = GPIO42, SCL = GPIO41**. Also on the 4-pin I2C connector (SCL/SDA/3V3/GND) |  ✅ 2026-12-13 s3-tft-demo: scan finds 0x6B and 0x77 on SDA 42 / SCL 41 |
| I2C power | The same TFT_I2C_POWER pin (GPIO21) must be high for the I2C connector and sensors; 5k pull-ups on SDA/SCL. Connector is SH1.0-4P (Qwiic/STEMMA QT) | |
| BMP280 | Pressure + temperature on the I2C bus above. Probably **0x77** (see next row) |  ✅ 2026-12-13: **0x77**, chip id 0x58 |
| QMI8658C | 6-axis IMU on the same I2C bus, INT1 = GPIO3. Probably **0x6B** |  ✅ 2026-12-13: **0x6B**, WHO_AM_I 0x05 |
| Seller's addresses | ✅ confirmed by scan: the listing text has the two swapped. The listing is self-contradictory: it says BMP280 = 0x6B and QMI8658C = 0x77, which looks swapped (BMP280 is only ever 0x76/0x77, QMI8658 is 0x6A/0x6B). Its I2C scan shows 0x6B and 0x77, consistent with QMI8658C = 0x6B, BMP280 = 0x77. | |
| Seller's libraries | Arduino only (TFT_eSPI, Adafruit BMP280, SensorLib). For ESP-IDF v6 / ESPHome use the component manager or ESPHome's `bmp280_i2c` and `qmi8658`-style drivers instead | |
| Header pins | A0-A5 = GPIO18, 17, 16, 15, 14, 8; D5/D6/D9/D10/D11/D12/D13 = GPIO5, 6, 9, 10, 11, 12, 13; RX/TX = GPIO2/1 | |

## Observations (2026-12-13)
- BMP280 reads 45 C shortly after boot with Wi-Fi started: it sits right next to the ESP32-S3 and the regulator, so it
  reads well above room temperature (self-heating). Treat the absolute value as unreliable; trends and pressure are fine.
- ✅ 2026-12-13, confirmed by Andrew with `projects/s3-tft-demo`: display (ST7789, landscape: swap_xy, mirror_y, gap 40,53,
  invert on, needs the gamma tuning in board.c), backlight GPIO45 PWM, NeoPixel GPIO33 (+ power GPIO34), BOOT GPIO0.
- The green CHG LED blinks rapidly while no LiPo is connected (hardware, not controllable).

## Cautions
- TFT_I2C_POWER (GPIO21) gates the display and the I2C bus power on the Adafruit design. If I2C scans find nothing,
  drive it high first. Check this before assuming the sensors are dead.
- The seller says no strapping pins are exposed ("you can use any of them"). That is wrong for ESP32-S3 in general
  (GPIO0 is the BOOT strap, GPIO3/45/46 are straps too), and GPIO45 is the TFT backlight here. Leave GPIO0 alone
  as an output, and don't pull GPIO45 low during reset.
- GPIO26-32 are used internally by flash/PSRAM on this module and aren't broken out. Don't try to use them.
- ESP-IDF needs `CONFIG_SPIRAM` in quad mode (not octal) for the 2 MB PSRAM.
- Windows 10 or newer is required for the S3 USB bootloader. Not a concern here (Windows 11).
