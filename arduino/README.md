# 🦶 qtdrum pedal — Bluetooth footswitch (ESP32-C3 SuperMini)

A DIY 4-button Bluetooth pedal for qtdrum. The board shows up as a **Bluetooth keyboard**: no driver, no change to qtdrum, it works with any app that takes keyboard shortcuts.

| Pedal | GPIO | Key sent | Assign it to (qtdrum › Options) |
|-------|------|----------|---------------------------------|
| 1     | 3    | `F13`    | Play / stop                     |
| 2     | 4    | `F16`    | Tempo up                        |
| 3     | 5    | `F17`    | Tempo down                      |
| 4     | 6    | `F18`    | Restart the loop                |

F13–F18 exist on no regular keyboard, so they never clash with anything and don't depend on the keyboard layout (AZERTY/QWERTY). F14 and F15 are skipped: macOS uses them for screen brightness.

## 🛒 Parts

- ESP32-C3 SuperMini
- 4 momentary footswitches ("soft touch", **not** latching)
- An aluminium enclosure (e.g. Hammond 1590BB) and some wire
- Optional, to go wireless: a **TP4056 module with battery protection**, a 500–1000 mAh LiPo and an on/off switch

## 🔌 Wiring

Each footswitch goes between a GPIO and GND. The internal pull-ups are used: no resistor needed.

```
                ESP32-C3 SuperMini
              ┌────────────────────┐
  pedal 1 ────┤ GPIO3              │
  pedal 2 ────┤ GPIO4              │
  pedal 3 ────┤ GPIO5              │
  pedal 4 ────┤ GPIO6          5V  ├──── OUT+ TP4056 (optional, via the on/off switch)
              │                GND ├──┬─ OUT- TP4056 (optional)
              └────────────────────┘  │
  other leg of every pedal ───────────┘
```

- Avoid **GPIO 2, 8 and 9**: they are boot strapping pins (8 is the on-board LED, 9 the BOOT button).
- **Powered by USB-C**: any USB charger or power bank works.
- **On battery**: LiPo on the TP4056 `B+`/`B-` pads, TP4056 `OUT+` → on/off switch → `5V` pin of the board, `OUT-` → `GND`. Charge it through the TP4056's own USB socket. Don't plug the board's USB-C in while the switch is on (the two supplies would fight); switch off first.
- Long wires between the pedals and the board? Add a 10 kΩ pull-up to 3V3 and a 100 nF capacitor to GND on each input.

## 💾 Flashing

1. Arduino IDE › *Boards Manager*: install **esp32** by Espressif Systems, **version 4.0.0 or later** (the sketch uses the new BLE API).
2. *Library Manager*: install **Bounce2**.
3. Open `qtdrum_pedal/qtdrum_pedal.ino`, pick the board **ESP32C3 Dev Module** and enable *Tools › USB CDC On Boot* (for the serial monitor).
4. Upload. If the board isn't detected: hold **BOOT**, press **RESET**, release **BOOT**, then upload again.

Or from the command line:

```bash
arduino-cli compile --upload -p <port> --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc arduino/qtdrum_pedal
```

The serial monitor (115200 baud) prints each pedal press, handy to check the wiring before pairing.

## 📶 Pairing

1. Power the pedal: the blue LED **blinks** (waiting for a connection).
2. On the computer, Bluetooth settings › pair **qtdrum pedal**.
3. The LED stays **on** once connected. Next time, it reconnects on its own.
4. In qtdrum › Options, click each shortcut field and press the matching pedal.

Each press sends a short key tap, even if you keep your foot down, so the computer never auto-repeats it.

## 🩺 Troubleshooting

The serial monitor (115200 baud) tells you what's going on: the Bluetooth address in use, how many computers are remembered, each connection / disconnection (with its reason code) and the pairing result.

- **Pairing fails, or the pedal connects but no key gets through**: in the computer's Bluetooth settings, *forget* **qtdrum pedal**, then pair again. Pairing succeeded when the monitor shows `Appairage réussi (chiffré : 1, mémorisé : 1)`.
- **The computer still won't pair after forgetting it** (macOS sometimes keeps stale keys for an address): change `ADDRESS_VARIANT` at the top of the sketch (any other value, e.g. `0x06`) and upload again. The pedal gets a new Bluetooth address and the computer sees it as a brand-new device.
- **It doesn't reconnect on its own**: that means the pairing wasn't remembered (`mémorisé : 0`). Forget the device and pair again.

Why *Secure Connections* is off: macOS refuses to pair an ESP32-C3 keyboard with LE Secure Connections enabled (Android accepts it). The pedal uses legacy pairing without a PIN instead (there's no screen or keypad to type one anyway).

## 🔧 Customising

Everything is in the `pedals[]` table at the top of the sketch: change a GPIO, a key, or add/remove pedals (up to the free GPIOs: 0, 1, 3–7, 10, 20, 21).
