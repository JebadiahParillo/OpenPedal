MacroPedal @VERSION@: a wireless one-button foot pedal with per-game Profiles.

## Downloads

| File | What it is |
| --- | --- |
| `MacroPedal-Configurator-@VERSION@-setup.exe` | Windows installer for the Configurator (Windows 10 1809 or later, x64) |
| `MacroPedal-firmware-@VERSION@.uf2` | Controller firmware for the Seeed XIAO nRF52840 |
| `MacroPedal-hardware-@VERSION@.zip` | The Holder in both styles (box with lid, round with end cap) and the thread test pieces (3MF or STL for printing, STEP for editing) |
| `SHA256SUMS.txt` | SHA-256 checksums of the files above |

## Installing the Configurator

The installer is not code-signed, so Windows SmartScreen may say "Windows
protected your PC". Click **More info**, then **Run anyway**. It installs for
your user only (no administrator prompt). Tick **Start with Windows** to keep
automatic Profile switching running in the tray.

## Flashing the firmware

1. Connect the Controller (the XIAO) to your computer by USB-C.
2. Double-tap its reset button. A drive named `XIAO-SENSE` (or similar) appears.
3. Drag `MacroPedal-firmware-@VERSION@.uf2` onto that drive. The Controller restarts
   by itself when the copy finishes.

If you are updating from older firmware, remove MacroPedal from Windows'
Bluetooth devices and pair it again: Windows caches the old HID descriptor.

## Licences

Firmware and Configurator: MIT. The installer also ships Qt (LGPL-3.0) and the
Microsoft Visual C++ runtime; see `licenses\` in the install folder. Hardware
and docs: CERN-OHL-P v2.
