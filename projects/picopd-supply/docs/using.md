# Setting up and using the supply

## First boot: pick any of three ways to join your Wi-Fi

The supply starts with no Wi-Fi saved. Plug a USB-C PD charger into the back; the LED blinks slowly (1 Hz).

**A. Home Assistant app (Bluetooth).** With HA's *Improv via BLE* integration (needs Bluetooth on your HA
machine or an ESPHome Bluetooth proxy), HA shows "Improv device found: PicoPD-XXXX" within a minute of power-up.
Click Configure, enter your Wi-Fi, done. Bluetooth stays on for 10 minutes after power-up, and only while no home
Wi-Fi is saved.

**B. Right after flashing (USB).** The browser flasher and any other Improv-serial tool can send Wi-Fi details over
the same USB cable. This works whenever the Super Mini is plugged into a computer.

**C. Phone browser (hotspot).**
1. Join the Wi-Fi network **`PicoPD-XXXX`**, password **`picopd-supply`**.
2. Open **http://192.168.4.1/setup**, enter your home Wi-Fi, and save. The supply reboots and joins it.

Then open **http://picopd.local** (or the IP your router shows). There's no login: anyone on your network can
open the page, so keep it on a network you trust. Home Assistant MQTT details and a new hotspot password go on the
same **Settings** page.

If home Wi-Fi isn't reachable within 15 s of power-up, the hotspot starts again, so you can always get in. Change
settings any time from the **Settings** link at the bottom of the page.

**Start over:** plug in and unplug within 10 seconds, three times in a row. Wi-Fi, passwords and MQTT settings
reset (the firmware stays).

**Optional password.** Builds with `CONFIG_SUPPLY_WEB_PASSWORD=y` (off by default; add it to your variant's
`.defaults` file) show a device password field on the Settings page. Once one is set, the page, the API and
firmware updates need it (HTTP Basic auth, any user name). Leaving it empty, or ticking "Remove the password",
keeps the page open. Forgot it: the three-power-cycle reset above clears it.

## Home Assistant

1. In HA, install the **Mosquitto broker** add-on and the **MQTT** integration (Settings → Devices & services).
   Create an HA user for MQTT, or use your own.
2. On the supply's setup page, enter the broker as `mqtt://homeassistant.local` (or `mqtt://<HA IP>`), plus that
   user and password. Save.
3. The supply appears in HA as a device with:

| Entity | Type | Notes |
|---|---|---|
| Output | switch | On / off |
| Set voltage | number | Picks the charger profile that can do it. Fixed chargers only accept their steps (±0.25 V) |
| Current limit | number | 0.1 to 5 A |
| Voltage, Current, Power | sensors | Updated every 2 s |
| Board temperature, Charger mode, Trip, Charger profiles | sensors | Diagnostics |

Anyone who can publish to your broker can control the supply, so keep the broker password-protected (the
Mosquitto add-on is by default).

## The page

- **Volts / Amps / Watts / Board** update several times a second.
- **Charger profiles** are the voltages your charger offers. The dot marks the live one.
- **Voltage and current limit**, then **Apply**.
- **The big button** switches the output. It always starts **off** after power-up.
- **28 V** profiles stay hidden until you unlock them (they need an EPR charger and a 240 W cable).

## Charger modes

| | Fixed-voltage charger | PPS charger | AVS charger (PD 3.1) |
|---|---|---|---|
| Voltage | The charger's steps (5, 9, 15, 20, maybe 28 V) | Any value in the charger's PPS range | 15 to 28 V |
| Current limit | Firmware trip only | Charger limits current (coarse steps), plus firmware trip | Firmware trip only |
| Switching voltage | Turns the output off; tap to turn back on | Live | Live |

The firmware trip turns the output off when current stays over your limit for about 60 ms, or when the board
passes 80 °C. It also sets the power chip's own over-current threshold. Neither is fast enough for a dead short;
the fuse and the charger's own protection cover that.

## Status LED

| Pattern | Meaning |
|---|---|
| Solid | Output on |
| Short blip every 3 s | Output off, all normal |
| Fast blink (4 Hz) | Tripped (over-current, over-temperature or charger fault). Turn it back on from the page |
| Slow blink (1 Hz) | Hotspot mode |
| Double blip every 2 s | Power chip not answering |
| Very fast flicker | Firmware update in progress |

## JSON API

No authentication by default. If your build has the password option on and a password is set, add it as HTTP
Basic auth (`curl -u admin:<password> ...`).

| Call | What it does |
|---|---|
| `GET /api/status` | Live readings, mode, trip, selected profile, available profiles, firmware version |
| `POST /api/output?on=1` / `?on=0` | Output on / off |
| `POST /api/set?pdo=N&mv=MV&ma=MA` | Select profile N (from `pdos` in status), voltage in mV, current limit in mA |
| `POST /api/epr?on=1` / `?on=0` | Unlock / lock the 28 V profiles |
| `POST /api/ota` (raw .bin body) | Firmware update |
| `GET` / `POST /api/setup` | Read / change Wi-Fi and passwords (form fields `wifi_ssid`, `wifi_pass`, `dev_pass`, `dev_pass_clear`, `ap_pass`, `mqtt_url`, `mqtt_user`, `mqtt_pass`) |

Example:
```
curl -u admin:secret123 http://picopd.local/api/status
curl -u admin:secret123 -X POST "http://picopd.local/api/set?pdo=2&mv=9000&ma=2000"
curl -u admin:secret123 -X POST "http://picopd.local/api/output?on=1"
```
