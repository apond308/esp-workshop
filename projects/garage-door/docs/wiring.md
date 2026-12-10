# Wiring

**Everything here is low voltage (5 V USB, 3.3 V logic, and the opener's low-voltage button circuit). Never connect
the relay contacts to mains.** Unplug the opener while you work on its terminals.

## The plan: reuse what's in the garage
The garage already has an ESP32-C3 Mini with a relay and a reed switch, running bare HomeKit firmware (not HA or
ESPHome). This project reflashes that board with ESPHome and keeps the existing wiring. So the pin map below must
match the existing board, not the other way round.

**Pins verified 2026-12-10** (photos from Andrew + a live reed probe over Wi-Fi). To change them, edit only the
`substitutions:` block at the top of `garage-door.yaml`.

| GPIO | Wire | Function | How verified |
|---|---|---|---|
| 0 | green | Relay module IN. Module jumper on **H** = relay on when the pin is HIGH (`relay_inverted: "false"`) | wire on the pad marked "0" in the photo; jumper read by Andrew |
| 1 | brown | Reed switch; other leg on GND. LOW = magnet near = door closed | read LOW with the door closed, went HIGH when Andrew opened it |
| 5V / GND | red / black | Relay module power | photo |
| 8 | — | Onboard LED, mirrors the relay | (SuperMini Plus board notes) |
| 18/19 | — | USB-C | — |

Board: ESP32-C3 SuperMini (Plus not confirmed), on garage Wi-Fi at 10.0.0.46, about -50 dBm. The relay module is a
red 1-channel opto board marked "supports high/low level trigger", powered from the SuperMini's 5V.

## Opto relay modules (if that's what's fitted)
Blue 1-channel modules with VCC, JD-VCC, GND and IN pins: power **JD-VCC from 5V** and **VCC from 3V3**, with the
VCC–JD-VCC jumper **removed**. With the jumper on, a 3.3 V "HIGH" can leave the opto LED half on and the relay stuck
on. This garage's module is the jumper-selectable type instead, set to H.

## Relay to opener
Relay **COM** and **NO** go to the opener's two wall-button terminals, in parallel with the wall button. Never use
NC: a dead ESP must leave the door alone.

## Reed switch
One leg to the reed GPIO, the other to GND. The internal pull-up is used. If the wire is cut or the switch falls off,
the controller reports the door as **open** (the fail-safe direction).

## Bench test before it goes back on the door
1. Unplug the board from the relay/opener, or disconnect the relay's COM/NO from the opener.
2. Flash over USB and capture the log until `garage-door: ready`.
3. Short the reed GPIO to GND: the log shows `reed: door CLOSED`. Release it: `reed: door NOT CLOSED`.
4. With the reed shorted ("closed"), send `open` from `tools/api.py` or HA: the log shows `relay: pressing opener
   button` and the onboard LED blinks once for 0.5 s. If the relay module is connected, listen for one click and check
   COM–NO continuity during the pulse only.
5. Send `open` again right away: it's ignored (`open ignored: ...`). Release the reed and send `close`: one press.
6. Only then reconnect COM/NO to the opener.
