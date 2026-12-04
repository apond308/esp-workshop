# Flashing the firmware

There are two chips to flash, both **before** you wire everything and close the case:

1. the PicoPD's own **RP2040**, once, so it stays off the I2C bus
2. the **ESP32-C3 Super Mini**, once over USB; later updates go over Wi-Fi

> Never plug the PicoPD's USB-C and the Super Mini's USB-C in at the same time.

## 1. RP2040 (PicoPD Pro only)

Use `rp2040_sleep.uf2` from the release (or build it, see below). It puts every RP2040 pin in high-impedance
and sleeps forever, so the ESP32 owns the power chip. CentyLab's `AP33772S_Eval.uf2` also works but draws more.

1. Hold **BOOT** on the PicoPD and plug **its** USB-C into a computer.
2. A drive called `RPI-RP2` appears. Drag `rp2040_sleep.uf2` onto it. It disconnects by itself. Done for good.

To flash something else later, hold BOOT while plugging in again. The BOOT button is unreachable once the case
is closed.

## 2. ESP32-C3

### Option A: prebuilt binary (no tools)
TODO: browser flasher page (ESP Web Tools) once releases are published. Until then use Option B or esptool:

```
pip install esptool
esptool --chip esp32c3 write-flash 0x0 picopd-supply-merged.bin
```

### Option B: build it yourself
Install **ESP-IDF v6.0.x** (Espressif's installer: https://docs.espressif.com/projects/esp-idf/en/v6.0.3/esp32c3/get-started/), then from this folder:

```
idf.py --preset picopd build              # pick your variant, see the table in the README
idf.py --preset picopd -p <PORT> flash    # PORT: COM5, /dev/ttyACM0, /dev/cu.usbmodem...
```

The first build downloads two components (mdns, mqtt) through ESP-IDF's component manager, so it needs internet.

`secrets.h` is **not** needed. To bake your own Wi-Fi in for development, copy `main/secrets.example.h` to
`main/secrets.h` and fill it in (it's gitignored).

Plug only the Super Mini into USB for this. Its 5 V back-feeds the PicoPD enough for the power chip to answer, so
you can check the serial log: `idf.py -p <PORT> monitor` should show `AP33772S` found at 0x52 and `alive:` lines.

## 3. Updates over Wi-Fi

Use the new `picopd-supply.bin` (from `build/<variant>/`, or a release; not the merged one):

```
curl --data-binary @picopd-supply.bin http://picopd.local/api/ota
```

(add `-u admin:<device-password>` if you turned the optional password on; or the IP address instead of `picopd.local`). The output turns off, the supply reboots into the new
firmware, and it rolls back automatically if the new version fails to start its web server.

## Building rp2040-sleep
Needs the Raspberry Pi Pico SDK 2.x and an `arm-none-eabi` GCC.
Configure with `-DPICO_NO_PICOTOOL=1`, build, then `arm-none-eabi-objcopy -O binary rp2040_sleep.elf rp2040_sleep.bin`
and `python bin2uf2.py rp2040_sleep.bin rp2040_sleep.uf2`.
