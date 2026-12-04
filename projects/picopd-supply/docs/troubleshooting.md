# Troubleshooting

| Symptom | Likely cause and fix |
|---|---|
| LED double-blips every 2 s | ESP32 can't reach the power chip. Check the SDA/SCL/GND wires (GPIO4 → pin 1, GPIO3 → pin 2, G → pin 3) and that the RP2040 runs `rp2040_sleep.uf2` |
| No `PicoPD-XXXX` hotspot | Wait 15 s (it first tries home Wi-Fi). Check the LED is blinking at 1 Hz. If you saved a home network that's in range, the supply is on that network instead |
| Browser asks for a password | Only builds with the optional password on do that. Any user name, the device password you set. Forgot it: three quick power-cycles (each under 10 s) reset it |
| No charger profiles on the page | No PD charger connected (the page says so). Unplug the ESP32's USB-C and plug a USB-C PD charger into the PicoPD |
| `picopd.local` doesn't open | Some Android phones and Windows setups don't resolve `.local`. Use the IP from your router or the HA device page |
| Only 5/9/15/20 V offered, no adjustable voltage | Your charger has no PPS. Expected; see [charger modes](using.md#charger-modes) |
| Stuck at 3 A or no 28 V | The USB-C cable isn't a 5 A / 240 W EPR e-marked cable. 28 V also needs an EPR charger and unlocking on the page |
| Output trips immediately | Current limit too low for the load's inrush, or a real fault. Raise the limit or connect the load with the output off |
| Output switches off when changing voltage | Expected on fixed-voltage chargers: the charger renegotiates. Turn it back on |
| HA shows no device | Check the broker address starts with `mqtt://`, the MQTT user/password, and that the supply is on home Wi-Fi (not hotspot). Watch the serial log for `mqtt:` lines |
| HA doesn't find it over Bluetooth | Bluetooth only runs for 10 minutes after power-up and only while no home Wi-Fi is saved. HA needs Bluetooth (or an ESPHome BT proxy) near the supply |
| OTA upload fails with 401 | The optional password is on: add `-u admin:<device-password>` to the curl command |
| New firmware boots back into the old one | Automatic rollback: the new image didn't reach its web server. Check its serial log |
| Build fails with "coming soon" | You picked a variant that isn't written yet. Use `picopd` or `picopd-oled` |
