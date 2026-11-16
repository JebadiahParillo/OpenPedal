# Build guide

This guide takes you from parts to a working MacroPedal: a footswitch whose
Controller (a Seeed XIAO nRF52840) sits in a 3D-printed Holder screwed into
the Pedal Housing's side knockout, and runs on a small LiPo.

Capitalised words (Pedal, Controller, Holder, Profile and so on) have
exact meanings, defined in [CONTEXT.md](../CONTEXT.md). Once the pedal is
built, [the user guide](user-guide.md) explains how to set it up.

> **Not yet checked end to end.** The reference housing's knockout thread is
> ½" NPT (found with the thread test piece), but a Holder with that thread has
> not yet been checked in the housing. The Configurator's Bluetooth link and
> the release workflow have not yet been run on real hardware either. If
> something doesn't fit or work, please say so in the
> [issues](https://github.com/JebadiahParillo/MacroPedal/issues).

## Bill of materials

| Qty | Part | Where to get it | Notes |
| --- | --- | --- | --- |
| 1 | Seeed Studio **XIAO nRF52840** (Controller) | [Seeed Studio](https://www.seeedstudio.com/Seeed-XIAO-BLE-nRF52840-p-5201.html) (SKU 102010448, about $11), or Seeed's distributors (DigiKey, Mouser, Amazon) | Get it **un-soldered**: no pin headers, since the wires go straight to its pads. |
| 1 | Heavy-duty momentary **footswitch** in a metal housing with a threaded side knockout (Pedal) | [Twidec momentary foot switch on Amazon](https://www.amazon.com/dp/B07VBLRK6V) (the reference pedal) | Choose the **momentary** version, not latching. The Holder fits this housing: 97 × 106 × 48 mm, with a ½" NPT knockout. |
| 1 | **Protected** 3.7 V LiPo, **402030** (4 × 20 × 30 mm, about 200 mAh) | Any electronics supplier; search "402030 LiPo protected" | It must have a protection circuit: the Controller charges the battery but doesn't protect it. Check the polarity of the leads before you solder. |
| ~30 cm | Thin stranded hook-up wire (26–28 AWG) | Any electronics supplier | Two wires must fit together through the Holder's 5.5 mm wire bore. |
| 1 | 1 mm double-sided foam tape | Any hardware store | A small pad between the battery and the Controller. |
| 1 | USB-C **data** cable | | For flashing, configuring and charging. Some cables carry power only. |
| ~25 g | 3D-printing filament | | PETG (recommended, copes with a car or a warm room) or PLA. The Holder, lid and nut together are small. |

### Alternatives

| Instead of | You can use | What changes |
| --- | --- | --- |
| XIAO nRF52840 | **XIAO nRF52840 Sense** (same Seeed page, Sense option) | Nothing in the firmware; it ignores the IMU and microphone. The Holder is modelled on the standard board, so check that the Sense's extra parts clear the Holder's top wall. |
| XIAO nRF52840 | XIAO nRF52840 **Plus** | Untested. The Plus has extra pads on its underside, so the Holder may need a bigger `--under-controller-gap`. |
| Twidec footswitch | Any **momentary** footswitch with a metal housing and a threaded cable-entry knockout (often sold as "heavy duty foot switch, momentary, metal") | Find the knockout's thread with the [thread test piece](#1-check-the-knockouts-thread) and generate the Holder with `--thread`. A housing much smaller than 97 × 106 × 48 mm, or a knockout much lower than 17.75 mm above the floor, may hit the floor as you screw the Holder in; the Holder script warns about this. A plastic housing or a plain-hole knockout needs a different mount. |
| Footswitch with a cord | The same footswitch, with its mains cord removed | Only the switch contacts are used: nothing in MacroPedal touches mains voltage. **Never** plug the footswitch's cord in once it's wired to the Controller. |
| 402030 battery | Another protected single-cell LiPo | Pass its size with `--battery T W L` when you generate the Holder. A bigger battery lasts longer, but the script warns if the Holder would then hit the floor while it turns. |
| PETG | PLA | Fine indoors. PLA can soften in a hot car. |

Prices and listings change. The reference build used the parts linked above,
and none of the links are affiliate links.

Tools: a 3D printer, a soldering iron, flush cutters, a paperclip (to reach
the reset button), and ideally a multimeter.

## 1. Check the knockout's thread

The Holder screws into the Pedal Housing's knockout. On the reference housing
the knockout is **½" NPT**, the Holder's default, so
with that housing skip to step 2.

If your housing differs, find its thread first. Print the **thread test
piece**, a plate of four stubs (½" NPT, M20×1.5, PG13.5, PG11), and try each
stub in the knockout.

The 3MF and STL files are in the release's `MacroPedal-hardware-<version>.zip`
(`thread-test-piece.*`), or you can generate them yourself (see
[Building from source](developing.md#hardware)).

How to print it and how to read the result are in
[hardware/README.md → Thread test piece](../hardware/README.md#thread-test-piece).
Note which stub fits, and whether you had to change `--clearance`.

## 2. Print the Holder

The Holder is three parts: `holder`, `holder-lid` and `holder-nut`.

- **If the knockout is ½" NPT** and you use a 402030 battery, print the files
  from the release's hardware zip, or from `hardware/out/` after running
  `make_holder.py`. Use the 3MF or the STL, whichever your slicer prefers. They
  hold the same mesh.
- **Otherwise**, generate your own with `--thread` (and `--battery`, or
  `--thread-clearance` if your test stub needed a different clearance):

  ```bash
  freecadcmd hardware/make_holder.py -- --thread PG13.5 --out hardware/out
  ```

  Every option is in
  [hardware/README.md → Parameters](../hardware/README.md#parameters).

Orientation, supports and settings are in
[hardware/README.md → Print it](../hardware/README.md#print-it-1). In short:
print the Holder standing on its USB-C end with a brim, the lid and nut flat,
with three or more perimeters.

## 3. Flash the firmware

Flash and test the Controller on the bench before you build it in. Either way
works.

### From the release `.uf2` (no toolchain)

1. Download `MacroPedal-firmware-<version>.uf2` from the
   [Releases page](https://github.com/JebadiahParillo/MacroPedal/releases).
   If no release has been published yet, build the firmware with the Arduino
   IDE instead (below).
2. Connect the Controller to your computer with the USB-C cable.
3. Double-tap the Controller's reset button. A USB drive appears (it is named
   `XIAO-SENSE` or similar).
4. Copy the `.uf2` onto that drive. The Controller restarts by itself when the
   copy finishes, and the drive disappears.

### From the Arduino IDE

1. In **File → Preferences → Additional boards manager URLs**, add
   `https://files.seeedstudio.com/arduino/package_seeeduino_boards_index.json`.
2. In the Boards Manager, install **Seeed nRF52 Boards** (the release builds
   with version 1.1.13). Not "Seeed nRF52 mbed-enabled Boards": the firmware
   needs the Adafruit Bluefruit library that only the non-mbed core includes.
3. Open the `firmware/MacroPedal` folder (its `MacroPedal.ino`).
4. Choose **Tools → Board → Seeed nRF52 Boards → Seeed XIAO nRF52840**, and the
   Controller's port under **Tools → Port**.
5. Click **Upload**. If the port doesn't appear, double-tap reset and try
   again.

The firmware needs no other libraries. [Building from source](developing.md#firmware)
has the `arduino-cli` equivalent.

### Check it on the bench

A fresh Controller is a media remote: Tap = play/pause, Double Press = next
track, Long Press = mute (the out-of-box Default Profile).

1. Pair it with Windows (see [Pair it with Windows](#6-pair-it-with-windows)).
2. Play some music, then briefly touch a wire between the **D0** pin and a
   **GND** pin. That's a Tap: the music pauses about 0.3 s after you lift the
   wire (when the Multi-press Window closes).

## 4. Wire it

The Pedal is a plain switch between **D0** and **GND**: the firmware holds D0
high with the nRF52840's internal pull-up and reads a press when the switch
pulls it low. No resistor is needed.

```text
                      XIAO nRF52840 (top side, USB-C at the top)
                           ┌────[USB-C]────┐
  Pedal NO terminal ───────┤ D0        5V  │
                           │ D1       GND  ├─────── Pedal COM terminal
                           │ D2       3V3  │
                           │ D3       D10  │
                           │ D4        D9  │
                           │ D5        D8  │
                           │ D6        D7  │
                           └───────────────┘

                      underside battery pads
  LiPo red (+)   ──────── BAT+
  LiPo black (−) ──────── BAT−
```

- **Pedal:** use the pair of terminals that **close when the Pedal is
  pressed** (normally open, often marked NO and COM). Check with a multimeter
  if they aren't marked. Polarity doesn't matter. Normally closed contacts
  would read as a Pedal that is always down.
- **Battery:** solder the protected LiPo to the BAT+ and BAT− pads on the
  Controller's underside. **Check the polarity before soldering.** Reversing it
  can destroy the Controller. Keep the joints flat: the Holder leaves only
  1 mm between the Controller and the battery.
- Compare the pin positions with Seeed's own XIAO nRF52840 pinout before you
  solder.

Solder the battery before assembly, and the Pedal wires during it (step 5),
because they run through the Holder's shank.

## 5. Assemble it

Follow [hardware/README.md → Assemble it](../hardware/README.md#assemble-it).
In outline:

1. Try the thread: the nut on the shank, the Holder into the knockout, the
   cradle upright. Then take it apart again.
2. Solder the battery to the Controller (step 4).
3. Fit the Controller into the cradle, USB-C first, then flat under the top
   wall behind the corner stops.
4. Fit the battery under it with a 1 mm foam pad on top.
5. Screw the Holder in, with the nut on but loose.
6. Feed the Pedal's two wires through the shank's bore and solder them to
   **D0** and **GND**.
7. Turn the Holder upright and tighten the nut against the hub.
8. Snap the lid in.

You can charge, flash and configure through the USB-C opening. Reach the reset
button through its pinhole with a paperclip: double-tap it to get the UF2
drive.

## 6. Pair it with Windows

1. Press the Pedal to wake the Controller. It sleeps after the Idle Timeout
   (10 minutes by default) when it runs on battery.
2. In Windows, open **Settings → Bluetooth & devices → Add device →
   Bluetooth**, and choose **MacroPedal**.
3. It is now a Bluetooth keyboard. Windows should also show its battery
   level under **Bluetooth & devices**.

The Controller keeps its pairing through power loss and Sleep, and
reconnects by itself when woken. It is meant for one computer: to move it to
another, see
[the user guide → Move the Pedal to another computer](user-guide.md#move-the-pedal-to-another-computer).

### Remove and pair again after a firmware update

Windows caches a Bluetooth keyboard's HID descriptor when it pairs, and
ignores reports the cached descriptor doesn't describe. **After flashing
firmware whose HID descriptor differs from what was paired** (for example,
over the original prototype firmware), remove **MacroPedal** in **Settings →
Bluetooth & devices** and pair it again.

The symptom of a stale pairing is that Shortcuts work but Media Keys do
nothing. If in doubt, remove and pair again: it does no harm.

## 7. Install the Configurator

The Configurator is the Windows tray app that edits Profiles and switches
them to match the game in front.

1. Download `MacroPedal-Configurator-<version>-setup.exe` from the
   [Releases page](https://github.com/JebadiahParillo/MacroPedal/releases).
   Optionally, check it against `SHA256SUMS.txt`.
2. Run it. The installer is not code-signed, so Windows SmartScreen may warn
   you: see [the SmartScreen warning](../README.md#the-smartscreen-warning).
3. It installs for your user only, with no administrator prompt, into
   `%LOCALAPPDATA%\Programs\MacroPedal`. Leave **Start with Windows** ticked so
   automatic switching keeps running in the tray.

It needs 64-bit Windows 10 (version 1809 or later) or Windows 11. Uninstall it
from **Settings → Apps**.

If you build the Configurator yourself, use the MSVC build if you want
Bluetooth: MinGW builds of Qt have no Windows Bluetooth backend, so they offer
USB only. See [Building from source](developing.md#configurator).

## 8. Check it

Work through the **first build** section of the
[hardware checklist](hardware-checklist.md#first-build): flashing, pairing,
typing in a game, Sleep and wake, and the battery reading. Then read the
[user guide](user-guide.md) to set up your games.
