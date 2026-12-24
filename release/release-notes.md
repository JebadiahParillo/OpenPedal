OpenPedal @VERSION@: a wireless one-button foot pedal with per-game Profiles.

## What's new in 1.0.1

- The Configurator no longer opens a command prompt that closes the app when
  you close it.
- The Shortcuts in a Sequence show their keys, instead of "Choose a
  key", and changing Ctrl, Shift, Alt or Win on one works.
- The firmware only has a new version number. A Pedal on 1.0.0 doesn't need
  updating.

## Downloads

| File | What it is |
| --- | --- |
| `OpenPedal-Configurator-@VERSION@-setup.exe` | Windows installer for the Configurator (Windows 10 1809 or later, x64) |
| `OpenPedal-firmware-@VERSION@.uf2` | Controller firmware for the Seeed XIAO nRF52840 |
| `OpenPedal-hardware-@VERSION@.zip` | The Holder in both styles (box with lid, round with end cap) and the thread test pieces (3MF or STL for printing, STEP for editing) |
| `SHA256SUMS.txt` | SHA-256 checksums of the files above |

## Installing the Configurator

The installer is not code-signed, so Windows SmartScreen may say "Windows
protected your PC". Click **More info**, then **Run anyway**. It installs for
your user only (no administrator prompt). Tick **Start with Windows** to keep
automatic Profile switching running in the tray.

## Flashing the firmware

1. Connect the Controller (the XIAO) to your computer by USB-C.
2. Double-tap its reset button. A drive named `XIAO-SENSE` (or similar) appears.
3. Drag `OpenPedal-firmware-@VERSION@.uf2` onto that drive. The Controller restarts
   by itself when the copy finishes.

If you are updating from older firmware, remove OpenPedal from Windows'
Bluetooth devices and pair it again: Windows caches the old HID descriptor.

## Known limitations

- **Battery and Sleep aren't checked on hardware yet.** Running on battery,
  Sleep and wake, and the battery level reading have host tests, but no
  Pedal with a battery has been through the
  [hardware checklist](https://github.com/JebadiahParillo/OpenPedal/blob/main/docs/hardware-checklist.md)
  yet. Tap, Shortcuts, re-pairing and the Configurator over Bluetooth have.
  The battery check is planned for 1.1.
- The release is built with Qt 6.10.3.

## Licences

Firmware and Configurator: MIT. The installer also ships Qt (LGPL-3.0) and the
Microsoft Visual C++ runtime; see `licenses\` in the install folder. Hardware
and docs: CERN-OHL-P v2.
