// SPDX-License-Identifier: MIT
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include "sdkconfig.h"

#define NET_HOSTNAME CONFIG_SUPPLY_HOSTNAME

typedef enum { NET_CONNECTING = 0, NET_STATION, NET_HOTSPOT } net_mode_t;

// Joins the saved home Wi-Fi (settings.h); after 15 s without an IP, or with none saved, it starts its own
// hotspot instead.
// Also starts mDNS (tinybench.local) and the web server. Blocks until one of the two is up.
void net_start(void);
net_mode_t net_mode(void);
bool net_ota_running(void);

// "PicoPD-1A2B": the hotspot SSID, also used as the Bluetooth name.
const char *net_device_name(void);
// Current address for links ("192.168.1.42" or "192.168.4.1"), empty while connecting.
const char *net_ip(void);

// Tries to join ssid/pass now (up to ~20 s). On success saves them as the home network, leaves hotspot mode and
// writes the page to open next into url ("http://<ip>/setup" until a device password is set). On failure goes
// back to the hotspot and returns false. Used by Improv; safe to call from any task, one call at a time.
bool net_provision(const char *ssid, const char *pass, char *url, size_t url_len);
