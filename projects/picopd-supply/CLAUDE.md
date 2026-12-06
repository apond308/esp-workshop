# picopd-supply

Workshop-wide rules and the `esp.py` command reference are in the repo root `CLAUDE.md`. Read that first.

## Goal
A pocket USB-C bench supply: a CentyLab **PicoPD Pro** (AP33772S PD 3.1 sink, 5 A, up to 30 V) with an **ESP32-C3
SuperMini Plus** stacked underneath as the brain. The ESP32 drives the AP33772S over I2C and serves a phone page:
pick a charger profile, set voltage and current limit, switch the output, see live V / A / W / °C.
Design doc: Andrew's "PicoPD Pro mini bench supply plan" (2026-12-03). Enclosure CAD lives in `hardware/` (copied from
the project's `picopd-enclosure/v3` and `rotopd-enclosure` on 2026-12-04).

## Hardware
- **Board:** TENSTAR ESP32-C3 SuperMini Plus ([board notes](../../docs/boards/tenstar-esp32c3-supermini-plus.md))
- **Chip:** esp32c3
- **USB:** built-in USB-Serial/JTAG (GPIO18/19). Shows up as COM5 on Andrew's desktop.
- **PicoPD side:** RP2040 runs a parking firmware so it stays off the I2C bus: CentyLab's `AP33772S_Eval.uf2`
  (flashed 2026-12-03), or our own `rp2040-sleep/rp2040_sleep.uf2` (same job, lower power, see below).

| ESP32 pin | Connected to | Notes |
|---|---|---|
| 5V | PicoPD pin 36 (+5V, TPS62933 buck output) | ESP32 power. 500 mA rail, needs PicoPD VBUS > 5.5 V to regulate |
| G | PicoPD pin 3 (GND) | |
| GPIO4 | PicoPD pin 1 (GP0 / SDA0) | I2C SDA, 100 kHz. PicoPD has pull-ups; internal pull-ups also on |
| GPIO3 | PicoPD pin 2 (GP1 / SCL0) | I2C SCL |
| GPIO8 | Onboard WS2812 RGB LED (+ plain blue LED on the same pin) | Status colours via `espressif/led_strip` since 0.2.2 (verified 2026-12-06) |
| 3.3, GPIO1, 2, 9 | — | Unconnected |

I2C devices: AP33772S at **0x52**. The scan also finds something at **0x70**, origin unknown (not in the plan; the
OLED would be 0x3C). Harmless so far; find out what it is before adding another 0x70 device.

**Power and USB rule:** never have the PicoPD's USB-C and the SuperMini's USB-C plugged in at the same time.
With only the SuperMini plugged in, its 5 V back-feeds the PicoPD through pin 36 and the buck converter's body diode
and partly powers it (enough for the AP33772S to answer on I2C, with no charger). That's how bench flashing works.

## Open-source layout (added 2026-12-04, v0.2.0)
This folder is being kept publish-ready (see README.md). Licenses: firmware MIT (`LICENSE`), `hardware/` and `docs/`
CC BY-SA 4.0 (`hardware/LICENSE.md`); every source file has an SPDX line, keep adding it. Never copy code from
CentyLab's GPL AP33772S library (register facts only). Enclosure SCAD lives in `hardware/` now (render with
`hardware/make_stls.sh`); user docs in `docs/`; user-facing changes go in `CHANGELOG.md`.
- **Build variants:** `CMakePresets.json` + `variants/<name>.defaults` + `main/Kconfig.projbuild`.
  `idf.py --preset picopd-oled build`. The `default` preset = `picopd`, builds into `build/` with `./sdkconfig`,
  so `esp.py build` keeps working. RotoPD and encoder variants `#error` "coming soon" (`main/variant.h`).
- **Settings in NVS** (`main/settings.c`): home Wi-Fi, hotspot password, device password, MQTT broker. `secrets.h`
  is optional dev defaults only (`DEVICE_PASSWORD` too). Three quick power-ons (<10 s each) wipe them.
- **Auth (v0.2.1): none by default** (Andrew found the browser login prompt weird). `CONFIG_SUPPLY_WEB_PASSWORD=y`
  (Kconfig, default n) makes the Settings page (`/setup`, `main/setup.html`) offer an optional device password: HTTP
  Basic, any user name, on every page/API/OTA; empty = still open. With the option off, a stored `dev_pass` is ignored.
- **Improv Wi-Fi** (`main/improv.c`): serial over USB Serial/JTAG always; BLE (NimBLE) for 10 min after boot only
  while no home Wi-Fi is saved (BLE costs ~70 KB heap). `net_provision()` in net.c does the join + save.
- **Home Assistant** (`main/mqtt_ha.c`): MQTT discovery under `homeassistant/`, topics `picopd/picopd_xxxxxx/...`.
  Off when no broker URL. Needs the `espressif/mqtt` managed component (moved out of IDF 6).
- v0.2.1 is on Andrew's board (2026-12-04); see Status.

## Firmware layout (v0.1.4)
- `main/ap33772s.c`: register driver (datasheet DS46176 Rev. 6-2 + CentyLab AP33772S-Cpp).
- `main/supply.c`: the only I2C owner. 20 ms control loop: STATUS (read-clear) for new PDOs and chip faults,
  V/I every loop, temperature / VREQ every 240 ms, firmware OCP (limit exceeded 3 samples ≈ 60 ms), 80 °C trip,
  AVS re-request every 1 s, task watchdog (panic → reboot → output forced off at boot).
- `main/net.c`: Wi-Fi STA (`main/secrets.h`) → after 15 s, hotspot `PicoPD-XXXX` (password in secrets.h, default
  `picopd-supply`) at 192.168.4.1. mDNS `picopd.local`. HTTP: `GET /` page, `GET /api/status` JSON,
  `POST /api/output?on=0|1`, `POST /api/set?pdo=N&mv=..&ma=..`, `POST /api/ota` (raw .bin body).
- `main/index.html`: the phone page (embedded). Buttons give press feedback; ON/OFF and Apply show pending → confirmed/error states (v0.1.3). Profile buttons are rebuilt only when the PDO list changes (rebuilding them every poll dropped taps).
- LED patterns: on = solid; off = short blip every 3 s; tripped = 4 Hz blink; hotspot = 1 Hz; no AP33772S =
  double blip; OTA = flicker.
- Partitions: two OTA slots + rollback. Update over Wi-Fi:
  `curl --data-binary @build/picopd-supply.bin http://picopd.local/api/ota`

## Status
- 2026-12-03: v0.1.0 built and flashed over USB (PicoPD unpowered, back-fed). Verified from the serial log:
  AP33772S answers at 0x52 over the soldered wires, output forced off at boot, V/I/temp readback works
  (off and with no charger: 320 mV, 120 mA (offset/noise), 30 °C), 0 I2C errors, hotspot fallback
  comes up at 15 s, heap steady at ~179 KB.
- 2026-12-03 (later): Wi-Fi joins the home network (-63 dBm), `picopd.local` works. PicoPD flashed with
  `rp2040_sleep.uf2` (RP2040 left USB = dormant). ESP32 then ran from the PicoPD on a PC USB port (5 V, no PD).
  **OTA verified** (v0.1.1 uploaded over Wi-Fi, rebooted into it). Output switch verified with no load on the PC
  port: 0.32 V off → 5.04 V on → off again. v0.1.1 also re-evaluates the mode when OPMODE changes (PC port reads
  `legacy`, OPMODE 0x81).
- 2026-12-03, v0.1.2 on Andrew's 140 W fixed-only charger (no load, nothing soldered to VBUS yet): PDOs 5/9/15 V
  at 3 A and 20 V at 4.5 A (no EPR/28 V offered, see the 28 V note). Set + ON holds at 5.2 / 8.9 / 15.2 /
  20.4 V, no trips. Switching between fixed steps turns the output off by design (Andrew found that confusing, so
  the page now explains it and the button says "tap to turn on at 9 V").
- **Current offset:** CURRENT reads 120 mA (5 LSB) with nothing connected, at 5 V and 20 V in, output on or off, so
  it's a fixed offset, not self-draw. v0.1.2 learns the zero while the output is off and subtracts it
  (`ma_raw`, `zero_ma` in /api/status). Still to check: linearity with a known load.
- Next: solder the output side (fuse, XT30, TVS), meter-check polarity and voltage at the XT30, then a known load
  (current reading, firmware trip, chip OCPTHR trip). Try 28 V with a 240 W EPR cable.
- rp2040-sleep built and flashed 2026-12-03.
- 2026-12-04: **v0.2.0 flashed over USB** (COM5, back-fed, no charger), `picopd` preset; old `./sdkconfig` moved to
  `sdkconfig.v014.bak` first so BT/NimBLE came on. Serial log: AP33772S at 0x52 (+ 0x70), output forced off,
  settings "home Wi-Fi set (from secrets.h), device password NOT SET", joined home Wi-Fi (10.0.0.41, -60 dBm),
  BLE Improv advertising as `PicoPD-FEA1`, MQTT off. `/` → 302 `/setup`, `/setup` 200. Heap ~70 KB free, min 54 KB,
  steady over 1 min (was ~179 KB in v0.1.x; NimBLE + Improv cost ~110 KB; check it recovers after the 10 min BLE
  window). Harmless: one `i2c.master: probe device timeout` during the scan, `NimBLE: Failed to persist local IRK (rc=8)`.
  Not yet tested: setup page flow, auth, 3-power-cycle reset, Improv, MQTT.
- 2026-12-04 (later): Andrew set a password, got the browser login popup, and asked for no password at all. **v0.2.1**
  makes it an opt-in build option (default off) and runs BLE Improv only while no home Wi-Fi is saved. Flashed: page
  `/` 200 with no auth, `/api/setup` reports `password_option:false`, heap 142 KB free. His "missing voltage
  selection / profiles" was no charger connected (board back-fed from the PC: `mode none`, `pdos: []`); the page now
  says so.

## Project-specific notes
- **28 V (EPR):** the chip's PDCONFIG power-on value is 0x03 (EPR_MODE_EN and PPS_AVS_EN on), read back as 3 on
  2026-12-03, so the chip already tries EPR by itself. The 140 W charger still offered no EPR PDOs, most likely
  because the cable isn't a 240 W EPR one (UNVERIFIED). v0.1.4 adds a firmware lock instead of touching PDCONFIG:
  `POST /api/epr?on=0|1`, off at every boot; while locked, PDO8-13 are refused and hidden on the page, and locking
  while on an EPR profile turns the output off and returns to 5 V. Still unknown: whether the chip sends the EPR
  keep-alive itself (watch for a drop back to 5 V after a minute on 28 V).
- **AP33772S has its own OCP** (the plan said unconfirmed): OCPTHR (0x19), 50 mA/LSB, trips at 110 % of it
  after 30 ms debounce and latches FAULT (output off) until a new request. Firmware sets OCPTHR = limit / 1.1 on
  every request, alongside its own trip.
- The chip's PD current request is coarse: 0.25 A steps from 1.25 A (codes 0-15), not the 50 mA PPS steps in the
  plan. Fine-grained limits are enforced by our trip, not by the charger.
- **UVP vs PPS current limit (UNVERIFIED, matters for battery charging):** UVP is on by default at 80 % of VREQ. When a
  PPS charger current-limits, the voltage sags, which would trip UVP instead of holding constant current. Before
  enabling CC/CV charging, test this and probably clear CONFIG (0x04) bit 3 (UVP_EN) in PPS mode.
- **Power-up window:** with SYSTEM in its default auto mode the AP33772S switches the output on at 5 V by itself
  after the first negotiation, before the ESP32 has booted (~0.4 s). The firmware forces it off as its first
  action. Measure this window on the XT30 with a scope or meter before trusting "boots with output off".
- SYSTEM register values 0x11 = force off / 0x12 = force on come from CentyLab's library; the datasheet text
  extraction didn't include that table. Verify whether a chip FAULT still opens the switch in force-on mode
  (the firmware also switches off itself on any STATUS fault bit).

## rp2040-sleep (PicoPD's own MCU)
`rp2040-sleep/`: a Pico SDK 2.3 program that sets every RP2040 pad to high-impedance (no function, input buffer
and pulls off; the reset default would put pull-downs on SDA/SCL), stops the PLLs, and puts the crystal DORMANT
with no wake source. Saves the RP2040's ~20-25 mA. Flash: hold BOOT on the PicoPD while plugging **its** USB-C into
the PC, drag `rp2040_sleep.uf2` onto RPI-RP2. Must be done before the case is closed (BOOT button).
Build (Windows): xPack arm-none-eabi-gcc + Pico SDK, CMake/Ninja from the Espressif tools, `-DPICO_NO_PICOTOOL=1`,
then `objcopy -O binary` and `python bin2uf2.py in.bin rp2040_sleep.uf2`. No stdio is linked (its UART is on GP0).

## Public repo (TinyBench)
Published 2026-12-04 as **TinyBench** ("the TinyBench power supply" in public text): https://github.com/apond308/tinybench
(public), local checkout `C:\Users\apond\projects\wifi-pd-supply`. Layout there: `firmware/` (this folder's
firmware files), `hardware/`, `docs/`, `flasher/`; no CLAUDE.md. Browser flasher: https://apond308.github.io/tinybench/
(GitHub Actions builds `picopd` + `picopd-oled` in the `espressif/idf:v6.0.3` image; a `v*` tag makes a release with
binaries, STLs and `rp2040_sleep.uf2`). Changes made here must be copied over by hand (paths differ); the public repo
is now the place to publish from. Never name the repo or product after CentyLab, PicoPD or RotoPD.
- 2026-12-06: **v0.2.2** (OTA from the tinybench repo): mDNS name `tinybench` (http://tinybench.local), status on the RGB LED
  (green on, white blip off, red trip, blue hotspot, purple no chip, cyan OTA). Andrew confirmed both. Case v4.5 synced.
