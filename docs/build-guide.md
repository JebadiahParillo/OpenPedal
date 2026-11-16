# Build guide

This guide takes you from parts to a working MacroPedal: a footswitch whose
Controller (a Seeed XIAO nRF52840) sits in a 3D-printed Holder screwed into
the Pedal Housing's side knockout, and runs on a small LiPo.

Capitalised words (Pedal, Controller, Holder, Profile and so on) have
exact meanings, defined in [CONTEXT.md](../CONTEXT.md). Once the pedal is
built, [the user guide](user-guide.md) explains how to set it up.

> [!WARNING]
> **Not yet checked end to end.** The reference housing's knockout thread is
> ½" NPT (found with the thread test piece), but a Holder with that thread has
> not yet been checked in the housing. The Configurator's Bluetooth link and
> the release workflow have not yet been run on real hardware either. If
> something doesn't fit or work, please say so in the
> [issues](https://github.com/JebadiahParillo/MacroPedal/issues).

## Bill of materials

| Qty | Part | Where to get it | Notes |
| --- | --- | --- | --- |
| 1 | Seeed Studio **XIAO nRF52840** (Controller) | [Seeed Studio](https://www.seeedstudio.com/Seeed-XIAO-BLE-nRF52840-p-5201.html) (SKU 102010448, about $10). Any equivalent works: the same XIAO from Seeed's distributors (DigiKey, Mouser) is identical. | Get it **un-soldered**: no pin headers, since the wires go straight to its pads. |
| 1 | Heavy-duty momentary **footswitch** in a metal housing with a threaded side knockout (Pedal) | [Twidec LT-3 momentary foot switch on Amazon](https://www.amazon.com/dp/B07VBLRK6V) (the reference pedal, about $20). Any equivalent works: see [Footswitch](#footswitch). | Choose the **momentary** version, not latching. The Holder fits this housing: 97 × 106 × 48 mm, with a ½" NPT knockout. |
| 1 | **Protected** 3.7 V LiPo, **402030** (4 × 20 × 30 mm cell, 180–200 mAh) | [Winfox 402030 180 mAh on Amazon](https://www.amazon.com/dp/B0GDQFLLNN) (about $8). Any equivalent works: see [Battery](#battery). | It must have a protection circuit: the Controller charges the battery but doesn't protect it. This one's cell is 4 × 20 × 30 mm; with its protection board it measures 4 × 20 × 32 mm, which is what the Holder is made for. Check the polarity of the leads before you solder. |
| ~30 cm | Thin stranded hook-up wire (26–28 AWG) | Any electronics supplier | Two wires must fit together through the Holder's 5.5 mm wire bore. |
| 1 | 1 mm double-sided foam tape | Any hardware store | A small pad between the battery and the Controller. |
| 1 | USB-C **data** cable | | For flashing, configuring and charging. Some cables carry power only. |
| ~25 g | 3D-printing filament | | PETG (recommended, copes with a car or a warm room) or PLA. The Holder and its lid or cap are small. |

Some part links are affiliate links (Amazon Associates and Seeed Studio), so the project may earn from qualifying purchases at no extra cost to you, and any equivalent part works.

Prices and listings change; these were checked in November 2026. None of
the alternatives below has been built into a MacroPedal yet: they were
checked against their listings and the Holder script, not on real hardware.

### Alternatives

#### Controller

The firmware runs unchanged on every XIAO nRF52840 variant.

| Controller | Where to get it | What changes |
| --- | --- | --- |
| **XIAO nRF52840 Sense** | [Seeed Studio](https://www.seeedstudio.com/Seeed-XIAO-BLE-Sense-nRF52840-p-5253.html) (about $16). Any equivalent works. | Untested. Nothing in the firmware; it ignores the IMU and microphone. The Holder is modelled on the standard XIAO nRF52840, so check that the Sense's extra parts clear the Holder's top wall. |
| **XIAO nRF52840 Plus** | [Seeed Studio](https://www.seeedstudio.com/Seeed-Studio-XIAO-nRF52840-Plus-p-6359.html) (about $11). Any equivalent works. | Untested. The Plus has extra pads on its underside, so the Holder may need a bigger `--under-controller-gap`. The battery and edge pads are where the standard XIAO nRF52840 has them. |
| **XIAO nRF52840 Sense Plus** | [Seeed Studio](https://www.seeedstudio.com/Seeed-Studio-XIAO-nRF52840-Sense-Plus-p-6360.html) (about $18). Any equivalent works. | Untested. Both of the above: check the top wall, and allow for the underside pads with `--under-controller-gap`. |

#### Footswitch

Any **momentary** footswitch with a metal housing and a threaded cable-entry
knockout works. None of these listings states the knockout's thread or the
Pedal Housing's size, so:

- find the thread with the [thread test piece](#1-check-the-knockouts-thread)
  and generate the Holder with `--thread`;
- measure the knockout's centre above the floor. The Holder script checks
  the Holder against the reference housing's 17.75 mm, so it can't warn
  about a lower knockout: below about 17.75 mm the Holder may hit the floor
  as you screw it in.

A plastic housing or a plain-hole knockout needs a different mount.

| Footswitch | Where to get it | Pedal Housing | What changes |
| --- | --- | --- | --- |
| **TEMCo CN0003** cast aluminium, hardwired | [Amazon](https://www.amazon.com/dp/B00EF9D2DY) (about $32). Any equivalent works. | Probably the reference 97 × 106 × 48 mm: it's the same LT-3 style, and the whole pedal is the Twidec's size (201 × 101.5 × 75 mm against 200 × 101 × 75 mm). | Untested. No cord to remove. |
| **G&W** cast aluminium with foot guard | [Amazon](https://www.amazon.com/dp/B00IYODEJS) (about $36). Any equivalent works. | Not listed: measure it. The whole pedal is about 8 × 4 × 4 in with the guard. | Untested. Screw terminals, no cord. Check that the knockout is clear of the guard. |
| **DaierTek** IP65 cast aluminium | [Amazon](https://www.amazon.com/dp/B0GXDV88CJ) (about $44). Any equivalent works. | Not listed: measure it. The same LT-3 style as the Twidec. | Untested. Comes with a 6 ft mains cord and plug through a cable gland: remove both, then use the knockout the gland screwed into. |

Only the switch contacts are used: nothing in MacroPedal touches mains
voltage. If your footswitch has a cord, remove it, and **never** plug a
footswitch's cord in once it's wired to the Controller.

#### Battery

Every one of these has a protection circuit. Pass its size with
`--battery T W L` when you generate the Holder. A bigger battery lasts
longer, but the body grows with it: much wider than about 22 mm and the
Holder hits the floor while it turns (the script warns). Lead colours and
polarity aren't standardised, so check them with a multimeter before you
solder.

| Battery | Where to get it | Size (T × W × L) | `--battery` | Holder fit (½" NPT): box, round |
| --- | --- | --- | --- | --- |
| **Adafruit 150 mAh** | [Adafruit #1317](https://www.adafruit.com/product/1317) (about $6). Any equivalent works. | 3.8 × 19.75 × 26 mm | none | Fits the released Holder files unchanged. |
| **EEMB 502030 250 mAh** | [Amazon](https://www.amazon.com/dp/B08FD3V6TF) (about $9). Any equivalent works. | 5.3 × 20.5 × 32 mm | `5.3 20.5 32` | Clears the floor: reaches 16.3 mm (box), 15.6 mm (round) from the knockout's centre. |
| **Adafruit 350 mAh** | [Adafruit #2750](https://www.adafruit.com/product/2750) (about $7). Any equivalent works. | 5.2 × 19.6 × 36 mm | `5.2 19.6 36` | Clears the floor: 15.9 mm, 15.6 mm. |
| **YTKavq 702030 380 mAh** | [Amazon](https://www.amazon.com/dp/B0GHYXQ8QF) (about $11). Any equivalent works. | 7 × 20 × 30 mm | `7 20 30` | Clears the floor: 16.6 mm, 15.7 mm. |
| **Qimoo 702030 380 mAh** | [Amazon](https://www.amazon.com/dp/B0FT3HTSDX) (about $8). Any equivalent works. | 7 × 20 × 30 mm | `7 20 30` | Clears the floor: 16.6 mm, 15.7 mm. |

The fit figures come from the Holder script's own check, with the default
thread and the reference housing's knockout height (17.25 mm is the
limit). The reference Winfox (4 × 20 × 32 mm) reaches 15.8 mm in the box
style.

#### Filament

PLA instead of PETG is fine indoors, but PLA can soften in a hot car.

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

The Holder comes in two styles, each two parts: the **box** (`holder` and
`holder-lid`, the default) and the **round** body centred on the thread
(`holder-round` and `holder-round-cap`). Both are in the release. A
locking nut is optional (`--nut`), for a knockout whose thread doesn't
hold the Holder upright by itself. See
[hardware/README.md → Holder](../hardware/README.md#holder).

- **If the knockout is ½" NPT** and your battery is no bigger than
  4 × 20 × 32 mm including its protection board, print the files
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
[hardware/README.md → Print the Holder](../hardware/README.md#print-the-holder). In short:
print the Holder standing on its outer end with a brim, the lid or cap flat,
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

1. Try the thread: screw the empty Holder into the knockout until it's
   snug and upright. Then take it out again.
2. Solder the battery to the Controller (step 4).
3. Box: fit the Controller into the cradle, USB-C first, then flat under the
   top wall with its end edge behind the two end stops, and the battery
   under it with a 1 mm foam pad on top. Round: wait until the Pedal's wires
   are soldered (step 5), then slide the Controller and battery in together.
4. Screw the Holder in until it's snug and upright.
5. Feed the Pedal's two wires through the shank's bore and solder them to
   **D0** and **GND**.
6. Snap the lid (or end cap) on.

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
