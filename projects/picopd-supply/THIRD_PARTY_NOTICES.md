# Third-party notices

This project contains no copied third-party source code. It builds on, links against, or was written with
reference to the following:

| Component | Used for | License |
|---|---|---|
| [ESP-IDF](https://github.com/espressif/esp-idf) | ESP32 framework, linked into the firmware | Apache-2.0 |
| [espressif/mdns](https://components.espressif.com/components/espressif/mdns) | `picopd.local` name, fetched by the component manager | Apache-2.0 |
| [Raspberry Pi Pico SDK](https://github.com/raspberrypi/pico-sdk) | `rp2040-sleep` build; `rp2040-sleep/pico_sdk_import.cmake` is copied from it unchanged | BSD-3-Clause |
| Diodes Inc. AP33772S datasheet (DS46176 Rev. 6-2) | Register map in `main/ap33772s.*` | Reference only |
| [CentyLab AP33772S library](https://github.com/CentyLab) | Cross-check of register values (e.g. SYSTEM output control). No code copied | Reference only (library is GPL-3.0) |
| [CentyLab PicoPD Pro](https://github.com/CentyLab/PicoPD_Pro) / [RotoPD Pro](https://github.com/CentyLab/RotoPD_Pro) | Board dimensions, hole positions and pinouts used to design the enclosures | Reference only (RotoPD hardware is CC BY-SA 4.0) |

PicoPD, RotoPD and CentyLab are names of CentyLab products. This project is independent and not endorsed by
CentyLab.

Binary releases of the firmware include ESP-IDF and mdns (Apache-2.0) and, for `rp2040_sleep.uf2`, parts of the
Pico SDK (BSD-3-Clause). Their license texts are in those projects' repositories.
