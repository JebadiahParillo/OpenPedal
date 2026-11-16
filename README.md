# MacroPedal

A wireless, battery-powered foot pedal that types per-game Shortcuts,
Sequences, push-to-talk Holds and Media Keys as a genuine Bluetooth keyboard.

- A **Controller** (Seeed XIAO nRF52840) stores up to 32 **Profiles**, each
  binding the Pedal's **Gestures** (Tap, Long Press, Double Press, Triple
  Press) to **Actions**. It produces every keystroke itself.
- The **Configurator**, a Windows tray app, edits the Profiles over Bluetooth
  or USB, and switches the **Active Profile** when the game in front changes.
- A 3D-printed **Holder** screws into the Pedal Housing's side knockout and
  carries the Controller and its battery outside the metal box.

Domain vocabulary is defined in [CONTEXT.md](CONTEXT.md); design decisions
are in [docs/adr/](docs/adr/).

## Documentation

| Document | For |
| --- | --- |
| [Build guide](docs/build-guide.md) | Parts list, wiring, printing the Holder, flashing, assembly, pairing and installing the Configurator |
| [User guide](docs/user-guide.md) | Profiles, Gestures and Actions, automatic switching, Competitive Profiles, Profile Cycle, battery and Sleep, troubleshooting |
| [Hardware checklist](docs/hardware-checklist.md) | Manual tests on a real Controller |
| [Building from source](docs/developing.md) | Building and testing the firmware, Configurator and hardware, and cutting a release |
| [hardware/README.md](hardware/README.md) | The thread test piece and the Holder: parameters, printing, assembly |
| [configurator/README.md](configurator/README.md) | The Configurator's design and test suites |
| [docs/configuration-protocol.md](docs/configuration-protocol.md) | The USB and BLE configuration protocol, Gesture timing, power |
| [docs/sequences.md](docs/sequences.md) | How Sequences play |
| [release/README.md](release/README.md) | The release pipeline |

## Quick start

1. Build the pedal with the [build guide](docs/build-guide.md).
2. Flash the Controller: double-tap its reset button and copy the
   `MacroPedal-firmware-<version>.uf2` from the
   [Releases page](https://github.com/JebadiahParillo/MacroPedal/releases)
   onto the drive that appears.
3. Pair **MacroPedal** in Windows' **Settings → Bluetooth & devices**. Out of
   the box it is a media remote: Tap = play/pause, Double Press = next track,
   Long Press = mute.
4. Install the Configurator with `MacroPedal-Configurator-<version>-setup.exe`
   and set up your games (see the [user guide](docs/user-guide.md)).

### The SmartScreen warning

The Configurator's installer is not code-signed, so Windows SmartScreen may
say "Windows protected your PC" when you run it. Click **More info**, then
**Run anyway**. You can check the download against `SHA256SUMS.txt` from the
same release first. The installer installs for your user only, with no
administrator prompt.

### Things to know

- **Re-pair after a firmware update that changes the HID descriptor.** Windows
  caches a Bluetooth keyboard's HID descriptor when it pairs, and ignores
  reports the cache doesn't describe. If Shortcuts work but Media Keys do
  nothing, remove MacroPedal in **Settings → Bluetooth & devices** and pair it
  again.
- **Typed text assumes a US keyboard layout.** On another layout some
  characters come out differently (see [docs/sequences.md](docs/sequences.md)).
- **Competitive Profiles.** Some games' rules (CS2, FACEIT titles, Blizzard
  titles) ban one press producing several actions. Mark those games' Profiles
  **Competitive**: they can hold only Shortcuts, Holds and Media Keys.
- **Bluetooth needs the MSVC build of the Configurator.** The installer is
  one. A MinGW build works over USB only.

## Status

Every v1 feature is in, and the firmware, Configurator and hardware scripts
pass their automated tests. These have **not** been checked on real hardware
yet:

- The Pedal Housing's knockout thread is unconfirmed. The Holder assumes
  M20×1.5 until the thread test piece settles it, and it has not been printed.
- The Configurator's Bluetooth link and the release workflow have not been
  run end to end.
- Most of the [hardware checklist](docs/hardware-checklist.md) has not been
  run.

Please report what you find in the
[issues](https://github.com/JebadiahParillo/MacroPedal/issues).

## Repository layout

| Folder          | Contents                                                    | Licence    |
| --------------- | ----------------------------------------------------------- | ---------- |
| `firmware/`     | Controller firmware: portable core, Arduino board adapter, host tests | MIT        |
| `configurator/` | Qt 6 Configurator (Windows tray app)                        | MIT        |
| `hardware/`     | FreeCAD models and the parametric Holder                    | CERN-OHL-P |
| `docs/`         | Build guide, user guide, checklists, protocol, ADRs         | CERN-OHL-P |
| `release/`      | Installer script and release packaging                      | MIT        |

Code is licensed under the MIT licence ([LICENSE](LICENSE)). Hardware designs
and documentation are licensed under CERN-OHL-P v2
([hardware/LICENSE](hardware/LICENSE), [docs/LICENSE](docs/LICENSE)).
