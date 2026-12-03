#pragma once

#include <stdbool.h>

#define NET_HOSTNAME "picopd"

typedef enum { NET_CONNECTING = 0, NET_STATION, NET_HOTSPOT } net_mode_t;

// Joins the home Wi-Fi (secrets.h); after 15 s without an IP it starts its own hotspot instead.
// Also starts mDNS (picopd.local) and the web server. Blocks until one of the two is up.
void net_start(void);
net_mode_t net_mode(void);
bool net_ota_running(void);
