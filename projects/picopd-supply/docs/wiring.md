# Wiring (PicoPD Pro version)

No header pins anywhere: every wire is soldered straight into a plated hole. PicoPD pin numbers are its Pico-style
header positions: 1 = SDA0, 2 = SCL0, 3 / 8 / 37 / 38 = GND, 35 = +3.3 V, 36 = +5 V, 39 / 40 = switched VBUS
output. All pins used are at the PicoPD's USB-C end. The holes are 1.0 mm.

> Never run 5 A through Dupont jumpers or the supplied header strips. Use both VBUS holes and two GND holes.

## Power path

| # | From | To | Wire | Notes |
|---|---|---|---|---|
| 1 | PicoPD pin 40 (VBUS out) | Fuse, lead A | 20 AWG red, ~6 cm | Twist with wire 2, solder both to the fuse lead |
| 2 | PicoPD pin 39 (VBUS out) | Fuse, lead A | 20 AWG red, ~6 cm | Shares the current with wire 1 |
| 3 | Fuse, lead B | XT30 + cup | The fuse's own lead, short | 6.3 A Littelfuse 251, sleeved in heat-shrink |
| 4 | PicoPD pin 38 (GND) | XT30 − cup | 20 AWG black, ~6 cm | |
| 5 | PicoPD pin 37 (GND) | XT30 − cup | 20 AWG black, ~6 cm | Shares the return current with wire 4 |
| 6 | SMBJ33A TVS | Across the XT30 cups | Its own body | **Band (cathode) to +.** Backwards, it shorts the output and blows the fuse |

Stranded 20 AWG is a snug fit in the 1.0 mm holes: twist and tin the end, and snip 2-3 strands off the tip if needed.

## ESP32 to PicoPD

| # | ESP32-C3 Super Mini | PicoPD | Wire | Notes |
|---|---|---|---|---|
| 7 | 5V | pin 36 (+5V) | 28 AWG, ~5 cm | ESP32 power (from the PicoPD's 5 V buck) |
| 8 | G | pin 3 (GND) | 28 AWG, ~5 cm | Twist 8, 9 and 10 together |
| 9 | GPIO4 | pin 1 (SDA0) | 28 AWG, ~5 cm | I2C data. The PicoPD already has pull-ups |
| 10 | GPIO3 | pin 2 (SCL0) | 28 AWG, ~5 cm | I2C clock, 100 kHz |

Leave unconnected on the Super Mini: 3.3, GPIO1, GPIO2, GPIO8 (status LED) and GPIO9 (BOOT).

## Optional OLED leads (for the OLED lid)

| # | From | To OLED | Wire |
|---|---|---|---|
| 11 | PicoPD pin 35 (+3.3V) | VCC | 28 AWG (not pin 36) |
| 12 | PicoPD pin 8 (GND) | GND | 28 AWG |
| 13 | PicoPD pin 2 (SCL0) | SCL | 28 AWG, same hole as wire 10 |
| 14 | PicoPD pin 1 (SDA0) | SDA | 28 AWG, same hole as wire 9 |

## Routing
- Power wires (1-5) run along the PicoPD's component side to the front.
- ESP32 wires (7-10) run under the PicoPD from its far end and are soldered from the top.
- Keep the 5 A wires away from the Super Mini's antenna end; the PicoPD board should sit between them.

TODO: add a wiring diagram (SVG) and photos.
