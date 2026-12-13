# s3-tft-demo

Workshop-wide rules and the `esp.py` command reference are in the repo root `CLAUDE.md`. Read that first.

## Goal
Showcase demo for the TENSTAR TS-ESP32-S3 1.14" TFT board: every onboard feature on one screen UI (LVGL 9).
Pages (BOOT short press = next, long press = backlight 100/55/20 %): **Environment** (BMP280 temp/pressure/altitude +
60 s chart), **Motion** (QMI8658C bubble level, accel/gyro, shake counter), **System** (chip, PSRAM, heap, die temp),
**Wi-Fi scan** (live networks, RSSI colours). The NeoPixel follows the page (temperature colour, tilt colour, breathing)
and the red LED + NeoPixel flash on a shake.

## Hardware
- **Board:** TENSTAR TS-ESP32-S3 1.14 TFT (`docs/boards/tenstar-ts-esp32-s3-tft.md` has the pin map and what is verified)
- **Chip:** esp32s3 (ESP32-S3FH4R2: 4 MB flash, 2 MB quad PSRAM)
- **USB:** native USB-Serial/JTAG only; console is `CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG`. Port changes on every reset.
- Pins are defined once in `main/board.h`.

## Commands
`python tools/esp.py flash s3-tft-demo --port COMx --until "ui up"` (find COMx with `esp.py ports`).
The ESP32-S3 toolchain is not in the default install: `idf_tools.py install --targets esp32s3` was run on 2026-12-13
and `tools/esp.py` now adds the xtensa dirs to PATH itself.

## Status
- Builds clean (1.3 MB of 1.9 MB). Flashed and booting; sensors verified over serial (BMP280 0x77, QMI8658C 0x6B).
- NOT yet confirmed by eye: display orientation/offset/colours, backlight, NeoPixel colours, button, bubble direction.
  Orientation knobs: `board_display_init()` (swap_xy / mirror / gap 40,53 / invert / rgb order).

## Project-specific notes
- `main.c` flow: board_init (rails, LEDs, I2C) -> display -> LVGL port -> sensors task -> Wi-Fi scan task -> UI.
- TFT_I2C_POWER (GPIO21) and NEOPIXEL_POWER (GPIO34) must be high before the display / sensors / NeoPixel work.
- Wi-Fi only scans while the Wi-Fi page is showing.
