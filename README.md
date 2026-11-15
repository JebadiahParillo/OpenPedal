# MacroPedal

A wireless foot pedal that types per-game Shortcuts as a genuine Bluetooth
keyboard. Domain vocabulary lives in [CONTEXT.md](CONTEXT.md); design
decisions in [docs/adr/](docs/adr/).

## Repository layout

| Folder          | Contents                                                    | Licence    |
| --------------- | ----------------------------------------------------------- | ---------- |
| `firmware/`     | Controller firmware: portable core, Arduino board adapter, host tests | MIT        |
| `configurator/` | Qt 6 Configurator (Windows tray app)                        | MIT        |
| `hardware/`     | FreeCAD models and the parametric Holder                    | CERN-OHL-P |
| `docs/`         | Build guide, BOM, wiring, ADRs                              | CERN-OHL-P |

Code is licensed under the MIT licence ([LICENSE](LICENSE)). Hardware designs
and documentation are licensed under CERN-OHL-P v2
([hardware/LICENSE](hardware/LICENSE), [docs/LICENSE](docs/LICENSE)).

## Firmware

- `firmware/MacroPedal/src/core/` is the **Controller core**: portable C++11
  with no Arduino or Bluefruit dependencies. It takes timestamped Pedal edges
  and ticks, and emits HID reports.
- `firmware/MacroPedal/MacroPedal.ino` is the thin **board adapter** for the
  Seeed XIAO nRF52840 (Seeed nRF52 Arduino core, Adafruit Bluefruit).
  Open the `firmware/MacroPedal` folder in the Arduino IDE to build and flash.
- Out of the box, the Pedal is a media remote: Tap = play/pause, Double
  Press = next track, Long Press = mute (the Default Profile; see
  [docs/configuration-protocol.md](docs/configuration-protocol.md)).
- **Windows caches a Bluetooth device's HID descriptor** when it pairs, and
  ignores reports the cached descriptor doesn't describe. After flashing
  firmware with Media Keys over an older firmware (including the
  prototype), remove MacroPedal in Settings → Bluetooth & devices and pair
  it again. Do the same after any firmware update that changes the HID
  descriptor. Symptom of a stale pairing: Shortcuts work but Media Keys do
  nothing.
- Text typed by a Sequence assumes a **US keyboard layout**: on a computer
  set to another layout, some characters come out differently. See
  [docs/sequences.md](docs/sequences.md) for how Sequences play.

### Running the core tests on the host

Needs CMake, Ninja and a C++ compiler (the MinGW, CMake and Ninja bundled with
Qt under `C:\Qt\Tools` work):

```bash
cmake -S firmware/test -B firmware/build -G Ninja
cmake --build firmware/build
ctest --test-dir firmware/build --output-on-failure
```

## Hardware

`hardware/` holds the FreeCAD reference models and the headless scripts that
generate printable parts, starting with the thread test piece that identifies
the Pedal Housing's knockout thread. See [hardware/README.md](hardware/README.md).
