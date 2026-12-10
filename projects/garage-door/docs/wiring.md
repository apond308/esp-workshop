# Wiring

**Everything here is low voltage (5 V USB, 3.3 V logic, and the opener's low-voltage button circuit). Never connect
the relay contacts to mains.** Unplug the opener while you work on its terminals.

## The plan: reuse what's in the garage
The garage already has an ESP32-C3 Mini with a relay and a reed switch, running bare HomeKit firmware (not HA or
ESPHome). This project reflashes that board with ESPHome and keeps the existing wiring. So the pin map below must
match the existing board, not the other way round.

**Status: pins not confirmed yet.** `garage-door.yaml` uses placeholders from the old design (reed GPIO3, relay
GPIO10, relay active-LOW) until Andrew reads them off the existing board/firmware. To change them, edit only the
`substitutions:` block at the top of the YAML.

What to find out for the existing board:
| Question | Why it matters | YAML setting |
|---|---|---|
| Which GPIO goes to the relay module's IN? | Pulses the button | `relay_pin` |
| Does the relay click on when that pin is LOW or HIGH? | Wrong = relay held on (a stuck button press) | `relay_inverted` (`"true"` = on when LOW) |
| Which GPIO goes to the reed switch, and is the other leg on GND? | Door state | `reed_pin` |
| Is the reed closed (magnet near) when the door is **closed**? | Wrong = open/closed swapped | `inverted:` on the binary sensor |
| Exact board model (SuperMini / SuperMini Plus / other)? | LED pin, Wi-Fi quirks | board notes in `docs/boards/` |
| Relay module type (opto with JD-VCC jumper? 3.3 V or 5 V coil?) | See the opto note below | — |

## Pin map (placeholders until confirmed)
| GPIO | Function | Notes |
|---|---|---|
| 3 | Reed switch input | pull-up, LOW = closed |
| 10 | Relay IN | active-LOW, forced off at boot |
| 8 | Onboard LED | mirrors the relay (active-HIGH on the SuperMini Plus, verified) |
| 18/19 | USB | programming/log port: don't touch |

Avoid if possible: GPIO2, 8, 9 (strapping), 12–17 (flash), 20/21 (UART). If the existing board uses one of these for
the relay, it's probably fine, but tell the agent so it can check the boot behaviour on the bench.

## Opto relay modules (if that's what's fitted)
Blue 1-channel modules with VCC, JD-VCC, GND and IN pins: power **JD-VCC from 5V** and **VCC from 3V3**, with the
VCC–JD-VCC jumper **removed**. With the jumper on, a 3.3 V "HIGH" can leave the opto LED half on and the relay stuck
on. Since the existing board already works with HomeKit, its relay wiring is presumably fine. Just confirm which level
turns it on.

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
