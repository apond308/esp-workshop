// SPDX-License-Identifier: MIT
// Improv Wi-Fi (https://www.improv-wifi.com): hand the supply your Wi-Fi from the Home Assistant app or
// ESPHome's web flasher, over Bluetooth LE or the USB serial port, instead of using the setup page.
#pragma once

// Starts the serial transport (always, it needs physical USB access) and, if the supply has no device
// password yet, the Bluetooth LE transport for CONFIG_SUPPLY_IMPROV_BLE_MINUTES minutes.
void improv_start(void);
