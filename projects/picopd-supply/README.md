# Pocket Wi-Fi USB-C bench supply

A gum-pack-sized bench power supply that runs from any USB-C PD charger and is controlled from your phone.
Plug a charger into the back, take power from the XT30 on the front, and set voltage, current limit and output
on/off from a web page. Live volts, amps, watts and board temperature update several times a second.

![PicoPD Pro version, exploded view](docs/images/picopd_exploded.png)

It's built from two off-the-shelf boards and a 3D-printed case, with no custom PCB:

- a **CentyLab PicoPD Pro** (AP33772S USB PD 3.1 sink, up to 5 A and 28 V on EPR chargers), or the larger
  **CentyLab RotoPD Pro** (240 W, up to 48 V; enclosure ready, firmware support planned)
- an **ESP32-C3 Super Mini Plus** stacked underneath as the brain, talking to the power chip over I2C

> This project is independent and not affiliated with or endorsed by CentyLab.

## Features

- Phone web page: pick a charger profile, set voltage and current limit, switch the output, see live readings
- Works with fixed-voltage chargers (5/9/15/20 V steps), PPS chargers (adjustable voltage, real current limit)
  and PD 3.1 AVS chargers (adjustable 15 to 28 V)
- Output always boots **off**; firmware over-current trip (about 60 ms) plus the chip's own OCP, 80 °C trip,
  hardware watchdog
- Three ways to join Wi-Fi, no recompiling: the Home Assistant app over Bluetooth (Improv), USB right after
  flashing, or the setup page on its own hotspot
- Home Assistant integration over MQTT: output switch, voltage, current limit and live readings as entities
- Web page, JSON API and over-the-air firmware updates (with automatic rollback); no login by default, optional
  device password as a build option
- Status LED with blink codes, visible through a light pipe
- Optional 0.91" OLED lid (in progress)

## Status

Working prototype (PicoPD Pro version). Verified on hardware with firmware v0.1.4: power-chip control, live
readings, fixed-voltage charger profiles, OTA updates. Firmware v0.2.x adds the setup page, Improv and Home
Assistant; v0.2.1 boots and serves the page on hardware, the rest is **not yet tested**. Still to verify before calling it v1:
setup, Improv and Home Assistant on hardware, behaviour under a real load, and the items in [docs/safety.md](docs/safety.md#known-limitations).

## Choose your build

Pick one variant and use its name everywhere: the firmware preset, the case files and the guides.

| Variant | Board | OLED | Rotary encoder | Firmware | Case |
|---|---|---|---|---|---|
| `picopd` | PicoPD Pro | | | ✅ | ✅ |
| `picopd-oled` | PicoPD Pro | ✅ | | ✅ (display output coming soon) | ✅ |
| `picopd-encoder` | PicoPD Pro | | ✅ | coming soon | coming soon |
| `picopd-oled-encoder` | PicoPD Pro | ✅ | ✅ | coming soon | coming soon |
| `rotopd` | RotoPD Pro | | | coming soon | ✅ |
| `rotopd-oled` | RotoPD Pro | ✅ | | coming soon | ✅ |
| `rotopd-encoder` | RotoPD Pro | | ✅ | coming soon | coming soon |
| `rotopd-oled-encoder` | RotoPD Pro | ✅ | ✅ | coming soon | coming soon |

Build the firmware for a variant with one command (ESP-IDF v6.0):

```
idf.py --preset picopd-oled build
idf.py --preset picopd-oled -p <PORT> flash
```

Plain `idf.py build` builds `picopd`. A "coming soon" variant stops the build with a message saying so. The
presets live in `CMakePresets.json`, each variant's settings in `variants/<name>.defaults`, and
`idf.py menuconfig` → *Supply build variant* shows the same switches.

## Build it

1. [Parts list](docs/bom.md)
2. [Print the case](docs/printing.md)
3. [Flash the firmware](docs/flashing.md) (do this **before** wiring and closing the case)
4. [Wire and assemble](docs/assembly.md), using the [wiring table](docs/wiring.md)
5. [Set it up and use it](docs/using.md)

Read [safety](docs/safety.md) first. Stuck? See [troubleshooting](docs/troubleshooting.md).

## Repository layout

```
main/            ESP32-C3 firmware (ESP-IDF v6.0)
variants/        per-variant firmware settings, selected by CMakePresets.json
rp2040-sleep/    tiny firmware that parks the PicoPD's own RP2040 so the ESP32 can own the power chip
hardware/        OpenSCAD enclosures for both boards + make_stls.sh
docs/            build and user guides
```

## License

- Firmware (`main/`, `rp2040-sleep/`, build files): [MIT](LICENSE)
- Enclosures (`hardware/`) and documentation (`docs/`): [CC BY-SA 4.0](hardware/LICENSE.md)

See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for what this builds on.
