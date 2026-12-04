# Assembly (PicoPD Pro version)

Time: about an hour. Have the [wiring table](wiring.md) open.

1. **Flash both chips first** ([flashing](flashing.md)). The RP2040's BOOT button is hidden once assembled.
2. **Insulate.** Put 1 mm foam tape on the PicoPD's back at the end opposite its USB-C. Its bare pads (GP10-17,
   SWD) must not touch the Super Mini.
3. **Stack.** Stick the Super Mini, components facing the PicoPD, onto the tape so its ceramic antenna overhangs
   the PicoPD's far end by about 5 mm.
4. **Signal wires (7-10).** Solder 28 AWG wires from the Super Mini's 5V, G, GPIO4 and GPIO3 to PicoPD pins 36, 3,
   1 and 2. Twist G, SDA and SCL together. Add the optional OLED leads (11-14) now if you want them later.
5. **Check the bus.** Plug only the Super Mini into USB and watch the serial log: the AP33772S must show at 0x52.
6. **Fuse.** Solder wires 1 and 2 (pins 40 and 39) to one fuse lead. Cut the other lead short.
7. **XT30.** Check the **+** mark on the XT30 faces the + mark on the case. Solder the fuse lead to the + cup and
   wires 4 and 5 (pins 38 and 37) to the − cup. Heat-shrink the fuse.
8. **TVS.** Solder the SMBJ33A across the cups, **band to +**.
9. **Test before closing**, with no load:
   - multimeter: no short between the XT30 cups
   - plug in the charger, open the page, switch the output on: the XT30 shows the set voltage, + on +
   - switch off: the XT30 reads near 0 V
10. **Close.** Glue the XT30 into its front-wall cradle, fit the light pipe, place the boards on the base posts,
    route the power wires along the PicoPD's component side, and screw on the lid with 2 x M2 x 8. Add feet.

TODO: photos for every step.

The RotoPD Pro version follows the same steps with its own [wiring](bom.md#rotopd-pro-version-enclosure-ready-firmware-support-planned);
a full RotoPD guide comes with its firmware support.
