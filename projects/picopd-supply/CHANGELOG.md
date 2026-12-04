# Changelog

User-facing changes, newest first. Versions match the firmware version shown at the bottom of the web page.

## 0.2.1 (2026-12-04)
- No login by default: the page, API and firmware updates open straight away, with no browser password prompt and no
  forced setup page. The device password is now an opt-in build option (`CONFIG_SUPPLY_WEB_PASSWORD`); when it is
  on, the Settings page can set or remove one.
- Bluetooth setup only runs while no home Wi-Fi is saved (saves ~70 KB of RAM once set up).
- The profile list explains when no charger is connected instead of showing nothing.
- First boot on hardware: boots, joins Wi-Fi, page and API answer.

## 0.2.0 (2026-12-04)
- First-boot setup page (`/setup`): join home Wi-Fi and set passwords from the phone, no recompiling.
  Settings live in flash; `secrets.h` is now optional.
- Device password protects the web page, the JSON API and firmware updates (HTTP Basic auth, any user name).
- With no home network saved, the supply goes straight to its hotspot instead of waiting 15 s.
- Forgotten password: three quick power-cycles (each under 10 s) reset Wi-Fi and passwords.
- "Settings" link at the bottom of the main page.
- Improv Wi-Fi: join Wi-Fi from the Home Assistant app over Bluetooth (first 10 minutes, until set up) or over
  USB right after flashing.
- Home Assistant over MQTT discovery: output switch, set voltage, current limit, live readings, diagnostics.
- Build variants: `idf.py --preset <variant>` for PicoPD/RotoPD, with/without OLED, with/without rotary encoder.
  RotoPD and encoder variants are marked coming soon; the OLED variant checks the module is wired.

## 0.1.4 (2026-12-03)
- 28 V (EPR) profiles are locked by default and can be unlocked from the page; locking while on 28 V turns the
  output off and returns to 5 V.

## 0.1.3
- Buttons show pressed / pending / confirmed / error states. Profile buttons no longer drop taps.

## 0.1.2
- Learns the current-sensor zero offset while the output is off and subtracts it.
- Switching fixed-voltage profiles turns the output off, and the page explains why.

## 0.1.1
- Over-the-air updates verified. Mode re-detected when the charger changes.

## 0.1.0
- First version: AP33772S control, live readings, output switch, firmware over-current and temperature trips,
  Wi-Fi with hotspot fallback, OTA updates with rollback.
