# Printing the case

Each case is one parametric OpenSCAD file. The STLs are generated from it:

```
hardware/make_stls.sh            # writes hardware/<board>/stl/*.stl (needs OpenSCAD 2021.01+)
```

Print the **base** and **one lid**: `lid.stl`, or `lid_oled.stl` if you're fitting the OLED (same base).

## Before you print: measure

Values marked `[MEASURE]` near the top of the `.scad` file are estimates. Check them on your own parts with
calipers and edit them, especially:

- the Super Mini's PCB thickness and the height of its USB-C connector
- the status LED's position on your Super Mini (for the light pipe)
- the XT30 housing face and length (genuine Amass vs clones differ)
- the OLED module and glass size, if you're using one

Then re-run `make_stls.sh`.

## Settings
| Setting | Value |
|---|---|
| Material | PETG (or ASA). PLA softens near a hot board, avoid it |
| Layer height | 0.2 mm (0.12-0.16 mm gives a nicer lid) |
| Walls | 3 perimeters |
| Infill | 30 % or more |
| Supports | None needed in the orientation from `part="print"` |
| Orientation | Base open side up; lid outside face down |

The lid lip has 0.15 mm clearance (`fit` in the `.scad`). If it's too tight or loose on your printer, change it
and re-render only the lid.

## Light pipe
Push a 3 cm piece of clear 1.75 mm filament through the side-wall hole until it touches the LED position, trim
it flush outside, and fix it with a drop of glue.
