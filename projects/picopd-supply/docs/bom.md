# Parts list

Prices are rough 2026 estimates in USD, not quotes. Buy a few spares of the small parts.

## PicoPD Pro version

### Boards
| Qty | Part | Notes | Approx. |
|---|---|---|---|
| 1 | CentyLab **PicoPD Pro** | USB PD 3.1 sink, AP33772S, 5 A. Tindie / Lectronz / Elecrow | $20-25 |
| 1 | **ESP32-C3 Super Mini Plus** (TENSTAR or equivalent) | The "Plus" has the ceramic antenna. 4 MB flash. Its LED is single colour | $3-5 |

### Inside the case
| Qty | Part | Notes | Approx. |
|---|---|---|---|
| 1 | **Amass XT30U-F** (female, solder cups) | Genuine Amass recommended. Glued into the front wall | $1-2 |
| 1 | **Littelfuse 251 series, 6.3 A fast-blow axial fuse** (Pico II) | In the + line, right at the XT30 | $1 |
| 1 | **SMBJ33A** TVS diode (unidirectional) | Across the XT30, band to + | <$1 |
| ~30 cm each | 20 AWG silicone wire, red and black | Two wires per pole share the 5 A | |
| ~1 m | 28 AWG silicone wire, a few colours | Board-to-board signals (26-30 AWG is fine) | |
| | Heat-shrink, assorted | Over the fuse and joints | |
| ~5 cm | 1 mm double-sided foam tape | Insulates the Super Mini from the PicoPD's back | |
| 3 cm | Clear 1.75 mm filament | Light pipe for the status LED | |
| 2 | M2 x 8 self-tapping screws for plastic | Lid | |
| 4 | 8 mm rubber bumper feet | Optional | |
| ~15 g | PETG or ASA filament | Case | |

### Optional OLED lid
| Qty | Part | Notes | Approx. |
|---|---|---|---|
| 1 | 0.91" 128x32 I2C SSD1306 OLED, 4-pin | Address 0x3C. Display firmware not written yet | $2-3 |

## RotoPD Pro version (enclosure ready, firmware support planned)

Same as above, except:
- **CentyLab RotoPD Pro** instead of the PicoPD Pro (240 W, up to 48 V, built-in INA238 and hardware OCP).
- **SMBJ48A** TVS instead of SMBJ33A (higher output voltage).
- 18 AWG silicone (one wire per pole) into the board's terminal holes; the screw terminal is left off.
- 6 board-to-board wires instead of 4 (adds 3.3 V and the INT line).

## Power and leads
| Qty | Part | Notes | Approx. |
|---|---|---|---|
| 1 | **240 W (5 A, EPR) e-marked USB-C cable**, 0.3-1 m | A normal 60 W cable silently caps you at 3 A / 20 V | $10-20 |
| 1 | USB-C PD charger, 65 W or more | Any works. For adjustable voltage and a real current limit, get one that lists **PPS** (e.g. 3.3-21 V at 5 A) | |
| | XT30 male leads, 18 AWG silicone | To alligator clips, mini grabbers, 4 mm banana, bare pigtails | $3-8 each |

## Tools
Soldering iron, flush cutters, multimeter, 3D printer (or a print service), USB-C data cable for flashing.
