# garage-door: agent guide

**Goal:** a simple, reliable garage door controller in Home Assistant. It replaces the bare-HomeKit firmware on the
ESP32-C3 Mini already in the garage, which was unreliable. One relay pulses the opener's wall-button terminals and one
reed switch reports "closed". In HA it's a single garage `cover` ("Garage Door"), and HA's HomeKit Bridge passes that
to Apple Home.

**This project is ESPHome, not ESP-IDF.** `tools/esp.py build/flash` don't apply here (and CI skips it, since there's
no `CMakeLists.txt`). Use the project's own ESPHome venv (commands below). Design reference: the older, never-flashed
`C:\Users\apond\projects\garage-door` (same design, retired in favour of this folder).

This is a **real physical door**. The rules below come before convenience.

## Files
- `garage-door.yaml`: the whole firmware. Pins are in the `substitutions:` block at the top. The safety design is
  documented at the top of the file: read it before changing anything.
- `bootstrap.yaml`: one-time USB firmware for the garage board: Wi-Fi + OTA + API + a read-only reed probe, **no outputs**, so it
  can't pulse the relay even before the pins are confirmed. Same device name and keys, so `garage-door.yaml` then goes on
  over Wi-Fi.
- `secrets.yaml`: gitignored (Wi-Fi, API key (also used for OTA), fallback AP password). Never print, log or commit it.
  `secrets.example.yaml` is the committed template.
- `docs/wiring.md`: pin questions for the existing board, wiring notes, bench test.
- `tools/api.py`: talks to the device over the ESPHome API like HA does (`list` / `state` / `watch N` / `open` / `close`).
- Serial logs: the workshop's `../../tools/serial_capture.py` (run with this project's venv Python).
- `.venv/`: ESPHome **2026.10.2**, the same pin as jarvis-desk. Create it once:
  `python -m venv .venv` then `.venv/Scripts/pip install esphome==2026.10.2` (`.venv/bin/...` on macOS/Linux).

## Commands (from this folder)
| Task | Command |
|---|---|
| Validate YAML | `.venv/Scripts/esphome config garage-door.yaml` |
| Build | `.venv/Scripts/esphome compile garage-door.yaml` |
| Flash over USB | `.venv/Scripts/esphome upload garage-door.yaml --device COMx` (find the port: `python ../../tools/esp.py ports`). **`upload` doesn't recompile:** run `compile` first after any change |
| | **Both YAMLs share one build folder** (same device name): `upload` sends whichever was compiled *last*. Always compile the file you're about to upload, right before uploading it |
| Flash over Wi-Fi | `.venv/Scripts/esphome upload garage-door.yaml --device garage-door.local` |
| Serial log (agent-safe) | `.venv/Scripts/python ../../tools/serial_capture.py --seconds 20 --reset --until "garage-door: ready" --log logs/boot.log` |
| Entities / states | `.venv/Scripts/python tools/api.py --host garage-door.local list` / `state` / `watch 30` |

## First flash (one time, over USB), then everything over Wi-Fi
The board currently runs bare HomeKit firmware with no ESPHome OTA, so the first flash needs a USB cable.
1. Unplug the board's power in the garage. Bring it to the desktop, or bring a laptop to it. Leave the relay
   connected or not: bootstrap drives no pins.
2. Plug in USB-C. If no port shows up (`esp.py ports`), hold BOOT while plugging in (download mode).
3. `esphome compile bootstrap.yaml` then `esphome upload bootstrap.yaml --device COMx`. ESPHome erases the old
   firmware's app; the HomeKit pairing is gone after this (remove the old accessory from Apple Home).
4. Serial log until `garage-door: bootstrap ready`, then check it answers on `garage-door.local` (`tools/api.py ... state`).
5. Put it back in the garage. From then on: `compile garage-door.yaml` + `upload ... --device garage-door.local`.
   No PC on site? Flash `.esphome/build/garage-door/build/firmware.factory.bin` from a laptop with
   https://web.esphome.io (Chrome/Edge, "Install", pick the file).

**Never run** `esphome logs`, `esphome run` or `esphome dashboard`: they stream forever and hang the session.
The first compile downloads ESPHome's own toolchain (several GB, several minutes).

## Safety rules
1. **Never send `open`/`close` (api.py, HA, anything that pulses the relay) unless Andrew has confirmed the relay is
   NOT connected to the opener, or the door area is clear and he is watching it.**
2. Keep the safety design: relay only pulsed, `restore_mode: ALWAYS_OFF`, `mode: single` + cooldown, and no
   open-when-open or close-when-closed pulses. No stop command, no raw "press" entity, and a missing sensor reads
   "open". If a change would weaken any of these, stop and ask.
3. Never wire the relay's NC contact. Never connect anything to mains.
4. No auto-close, timed close, or any automation that closes the door without a person present (crush/entrapment
   hazard). The opener's own safety beams still apply, because this only simulates the wall button.
5. Flashing/OTA is fine at any time (it can't move the door), as long as the relay pin stays off through boot.
   **Confirm `relay_inverted` before the first flash on the real board:** if it's wrong, the relay is held on, which
   is a stuck button press.
6. Guest access (expiring links, Apple Shortcuts) is **not** on this device. It's planned as a separate WSL service
   that goes through HA. Don't add web_server/HTTP control here for it.

## Status
- 2026-12-10: **running in the garage** (10.0.0.46, `garage-door.local`). First flash was the bootstrap firmware, from
  Andrew's laptop with web.esphome.io. Since then everything goes over Wi-Fi. Pins verified: relay GPIO0 (jumper H,
  `relay_inverted: "false"`), reed GPIO1 to GND (LOW = closed; watched it change when the door opened). The full
  `garage-door.yaml` is flashed, and the cover reports the real door state.
  Relay test passed with Andrew watching: one `close` → cover CLOSING → reed closed after ~12 s → CLOSED.
  HA side done the same day (with Andrew's OK, through the HA API, using the token in WSL `~/.config/homelab/ha-token`):
  auto-adopted ESPHome entry "Garage Door". Device renamed "Garage", so the entity is **`cover.garage_door`**
  ("Garage Door"). Automation `garage_door_webhook` (local-only webhook, `cover.toggle`) now targets it. The old MQTT
  device "ESP32 Garage" (`cover.esp32_garage_garage_door`, auto-close switch) was deleted. New HomeKit entry
  **"HASS Bridge 9R:21067"**, accessory mode, only `cover.garage_door`. The old `garage_camera` package automations
  still point at the deleted cover: the Pi camera is retired, so they were left as they are.
  **Next:** Andrew pairs the bridge in Apple Home (code in HA notifications) and removes the old HomeKit accessory.
  Then the logger goes to INFO.
- Next piece (separate project): guest access service in `~/wsl-homelab`.
