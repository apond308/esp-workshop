// SPDX-License-Identifier: MIT
// OPTIONAL. Copy to secrets.h (gitignored) to bake development defaults into your own builds.
// Normal users don't need this: the setup page (/setup on the hotspot) stores everything in flash,
// and saved settings always win over these defaults.
#pragma once
#define WIFI_SSID "your-ssid"
#define WIFI_PASSWORD "your-password"
#define HOTSPOT_PASSWORD "picopd-supply"  // the fallback hotspot's password (8+ characters)
#define DEVICE_PASSWORD ""                // web page / API / OTA password; only used with CONFIG_SUPPLY_WEB_PASSWORD=y. Empty = no password
