# Safety

This is a hobby bench supply built from development boards. Read this before you plug anything in.

## What protects you
- **6.3 A fast-blow fuse** in the output line: the only protection against a dead short that is faster than the
  charger's own.
- **TVS diode** across the output clamps spikes from motors and inductive loads.
- **Firmware current trip**: output off when current stays above your limit for about 60 ms.
- **AP33772S over-current threshold**: set to your limit on every change; trips after about 30 ms.
- **80 °C trip** on the board temperature sensor.
- **Output always starts off.** A watchdog reboots a hung ESP32, and every boot forces the output off.
- **Back-to-back output MOSFETs** on the PicoPD block current flowing back into the charger while the output is off.

## What it does not do
- **No isolation.** The output shares ground with the charger's USB-C. Don't connect it to mains-referenced gear.
- **The firmware trip is not a short-circuit limiter.** A dead short reaches the charger's limit in microseconds;
  only the fuse and the charger protect against it.
- **Fixed-voltage chargers can't limit current.** With a fixed-only charger the supply can only switch off after
  an over-current, not hold a constant current. **Don't charge batteries from a fixed-only charger.** Battery
  charging needs a PPS charger, and lithium cells need a proper charger with protection.
- **Connect loads with the output off**, especially ones with big capacitors (inrush).
- **No login by default, plain HTTP.** Anyone on your network can switch the output. Keep it on a network you trust
  and never expose it to the internet. The optional device password (`CONFIG_SUPPLY_WEB_PASSWORD`) only stops casual
  access: it travels unencrypted.

## Known limitations
To verify before v1 (tracked in the firmware notes):
- The power chip turns 5 V on by itself for a fraction of a second at power-up, before the ESP32 forces it off.
  Measure this window on your XT30 before trusting "boots off" with sensitive loads.
- Current readings have a fixed offset the firmware learns while off; linearity under load is not yet verified.
- With a PPS charger, the chip's under-voltage protection may trip instead of the charger holding constant current.
- An unidentified device answers at I2C address 0x70 on the prototype.
- Firmware v0.2.1 boots and serves the page on hardware; setup, Improv and Home Assistant are not yet tested there.
