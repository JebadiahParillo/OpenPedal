# Hardware

FreeCAD models and scripts for MacroPedal's printed parts. Licensed under
CERN-OHL-P v2 ([LICENSE](LICENSE)).

| Path                          | What it is                                                 |
| ----------------------------- | ---------------------------------------------------------- |
| `pedal+model.FCStd`           | Reference model of the Pedal Housing (97 × 106 × 48 mm)    |
| `seeed+holder.FCStd`          | Early, unfinished hand-drawn Holder                        |
| `make_thread_test_piece.py`   | Generates the thread test piece (3MF + STL + STEP)         |
| `make_holder.py`              | Generates the Holder (box with lid, or round with end cap; optional locking nut) as 3MF + STL + STEP |
| `pedalcad/threads.py`         | Thread specs and thread geometry, shared with the Holder   |
| `pedalcad/labels.py`          | Engraved text labels                                       |
| `pedalcad/thread_test_piece.py` | Builds and exports the test piece                        |
| `pedalcad/holder.py`          | Builds and exports the Holder; its parameters              |
| `pedalcad/xiao.py`            | The Controller's (XIAO nRF52840) dimensions, from Seeed    |
| `pedalcad/housing.py`         | The knockout's position and size in `pedal+model.FCStd`    |
| `pedalcad/shapes.py`, `cli.py` | Shared helpers                                            |
| `tests/`                      | Headless smoke tests                                       |

The scripts need FreeCAD 1.0 or later and run headless with `freecadcmd`
(on Windows: `C:\Program Files\FreeCAD 1.1\bin\freecadcmd.exe`). Commands below
run from the repo root. A script's own options go after `--`: `freecadcmd`
reads everything before that itself, and rejects options it doesn't know.

## Thread test piece

The Pedal Housing's side knockout is threaded. It measures about 19.5 mm
across, which fits several common conduit and gland threads. On the reference
housing it turned out to be **½" NPT**, which is now the Holder's default. If
your housing differs, print the test piece to find its thread. It is four stubs,
one per candidate:

| Stub label  | Thread                           | Pitch    | Notes                         |
| ----------- | -------------------------------- | -------- | ----------------------------- |
| `1/2 NPT`   | ½" NPT, 60°, tapered 1:16        | 1.814 mm | US conduit / pipe; Holder default |
| `M20 x1.5`  | M20×1.5 ISO metric fine, 60°     | 1.5 mm   |                               |
| `PG 13.5`   | PG13.5 (DIN 40430), 80°          | 1.41 mm  | European cable glands         |
| `PG11`      | PG11 (DIN 40430), 80°            | 1.41 mm  | European cable glands         |

Each stub is a 27 mm hex flange with 9 mm of male thread on top. The thread's
name is engraved in its tip.

### Generate the test piece

```bash
freecadcmd hardware/make_thread_test_piece.py
```

This writes to `hardware/out/` (git-ignored):

- `thread-test-piece.3mf` / `.stl` / `.step`: all four stubs on one plate
- `thread-test-<thread>.3mf` / `.stl` / `.step`: each stub on its own

The 3MF and STL files hold the same mesh, in millimetres; use whichever your
slicer prefers. The STEP files are for CAD.

Options go after `--`, for example a looser fit for a printer that runs
tight:

```bash
freecadcmd hardware/make_thread_test_piece.py -- --clearance 0.4 --out hardware/out
```

`--clearance` is the diametral allowance in mm subtracted from every male
thread (default 0.3).

The generated files are not committed. The release build ([#19](https://github.com/JebadiahParillo/MacroPedal/issues/19)) runs the
script and attaches the 3MF, STL and STEP files to the GitHub release.

### Print the test piece

- Print flange-down, with no supports. 0.2 mm layers or finer.
- Three or more perimeters, so the threads are solid.
- PLA or PETG is fine.

If you already suspect one thread, print just that stub and its nearest
rival (M20×1.5 and PG13.5 are very close in size).

### Find the knockout's thread

1. Clean any paint or burrs out of the knockout.
2. Try each stub by hand, square to the wall. Don't force it.
3. Read the result:
   - **The right stub** starts cleanly, turns without forcing and sits with
     little side-to-side wobble once it's in.
   - **A wrong stub** won't start, cross-threads, or goes in loose and rocks
     about. A thin knockout wall engages only a turn or two of thread, so
     don't rely on a wrong pitch binding. Compare the wobble instead.
   - **M20×1.5 vs PG13.5** are the pair most likely to confuse (20.0 vs
     20.4 mm, 60° vs 80° flanks). In an M20 hole the PG13.5 stub is likely too fat
     to start; in a PG13.5 hole the M20 stub goes in but wobbles.
   - **½" NPT** is tapered and noticeably larger (pitch 1.81 mm), so it
     won't start in any of the others. In an NPT knockout it gets steadily
     tighter as it goes in. Reaching the flange is fine, because the print
     clearance lets it run deeper than a metal fitting would.
   - **All too loose, or all too tight to start:** your printer's fit differs
     from the default. Reprint the closest stubs with a smaller (tighter) or
     larger (looser) `--clearance`.
   - **Nothing threads at all:** the knockout may be a plain hole. Measure
     its diameter and wall thickness.
4. Comment the result on the Holder issue
   ([#18](https://github.com/JebadiahParillo/MacroPedal/issues/18)), so the
   Holder's default thread can be set.

## Holder

The Holder screws into the Pedal Housing's side knockout and carries the
Controller and its battery outside the metal housing, so the Bluetooth
antenna isn't shielded. It comes in two styles; both have a threaded shank
that screws straight into the knockout's hub (the NPT taper holds it), a hex
collar to turn it by, and a body that stays outside the housing. In the
body, the Controller lies components-up under the top wall, with its USB-C
receptacle through the outer end. The battery lies under the Controller,
and a foam pad between them holds the Controller up. The top wall has
pinholes over the Controller's two LEDs and its reset button. The shank's
bore carries the Pedal's wires into the body.

**Box** (the default) is two printed parts:

- **Holder** (`holder.stl`): the shank, the collar and a rectangular
  **cradle**, open underneath.
- **Lid** (`holder-lid.stl`): closes the cradle from underneath and holds
  the battery up. A clip up each side wall snaps its hook into a groove
  along the wall's outside.

```text
            top wall: LED and reset pinholes
   ┌───────────────────────────────┐ ╱╲ hex collar
   │ USB-C ▐  Controller (XIAO) ▌stops  ╲
   │       ▐  foam pad         wire bay  ├──── shank ═══▶ into the knockout
   │        battery                │╲  ╱      (bore carries the Pedal wires)
  ┌┴───────────────────────────────┴┐╲╱
  └─ lid, clipped on at both sides ─┘
```

**Round** (`--style round`) is also two printed parts, about 27 mm across,
centred on the thread's axis so the body and the thread line up:

- **Holder** (`holder-round.stl`): the shank, the collar and a cylindrical
  body, closed at the collar end and open at the outer end.
- **End cap** (`holder-round-cap.stl`): closes the outer end and has the
  USB-C opening. Three clips (at the sides and the bottom, clear of the LED
  and reset pinholes) snap their hooks into a ring groove round the body.

The Controller and battery slide in from the open end, so solder the Pedal's
wires before you slide them in (see [Assemble it](#assemble-it)).

An optional **locking nut** (`--nut`, `holder-nut.stl`) jams against the
hub's outer face, for a knockout whose thread doesn't hold the Holder
upright by itself. It lengthens the shank by its thickness.

### Generate the Holder

```bash
freecadcmd hardware/make_holder.py
```

This writes `holder` and `holder-lid` (or, with `--style round`,
`holder-round` and `holder-round-cap`; with `--nut`, also `holder-nut`), each
as `.3mf`, `.stl` and `.step`, to `hardware/out/` (git-ignored), already in
their print orientation. Options go after `--`. For example, the round style
for a PG13.5 knockout and a 5 × 20 × 30 mm battery:

```bash
freecadcmd hardware/make_holder.py -- --style round --thread PG13.5 --battery 5 20 30 --out hardware/out
```

The script prints a `WARNING` if the parts would hit the table as you screw the
Holder in (see below). `-- --help` lists every option.

### Parameters

All lengths in mm. They are the fields of `HolderParams` in
`pedalcad/holder.py`, and every one is also a command-line option: the name
with dashes (`--thread-length 9`). The exceptions are `--thread`, `--style`,
`--nut`, and `--battery T W L` for the three battery sizes.

| Parameter | Default | What it does |
| --- | --- | --- |
| `thread_key` (`--thread`) | `1/2NPT` | Knockout thread: `M20x1.5`, `PG13.5`, `PG11` or `1/2NPT`. Set it from the thread test piece. |
| `style` (`--style`) | `box` | `box` (cradle and lid) or `round` (cylindrical body and end cap). |
| `nut` (`--nut`) | off | Add a locking nut, and lengthen the shank by `nut_thickness` for it. |
| `battery_thickness`, `battery_width`, `battery_length` (`--battery T W L`) | 4, 20, 32 | LiPo size, protection board included: a protected 402030 is usually about 4 × 20 × 32. Leave room for its leads. |
| `thread_length` | 7.5 | Thread that goes into the knockout, about four turns of ½" NPT. The reference hub is 10.5 mm deep. |
| `wall` | 2.0 | Body walls, top wall and lid plate. |
| `thread_clearance` | 0.3 | Taken off the shank thread's diameter, as on the test piece. Use whatever fitted there. |
| `fit` | 0.2 | Gap per side around the Controller and the battery. |
| `lid_fit` | 0.15 | Gap per side around the lid's lip and inside the clips. Raise it if the lid or cap won't go on, lower it if it falls off. |
| `usb_clearance` | 0.3 | Gap per side around the USB-C receptacle. |
| `collar_across_flats` | 27 | Hex size of the collar. 27 mm matches the test piece's flanges. |
| `nut_thickness`, `nut_across_flats`, `nut_clearance` | 5.0, 27, 0.3 | The locking nut, with `--nut`. The clearance is added to its thread diameter. |
| `wire_hole_diameter` | 5.5 | Bore for the Pedal's wires. |
| `led_hole_diameter`, `reset_hole_diameter` | 1.8, 1.6 | Pinholes in the top wall. |
| `under_controller_gap` | 1.0 | Space between battery and Controller, for the battery wires and the Controller's bottom pads. Fill it with a foam pad this thick. |
| `lid_lip` | 1.5 | Box: how far the lid's lip reaches into the cradle. |

The Controller's dimensions are in `pedalcad/xiao.py`. They come from Seeed's
dimension drawing and 3D model of the XIAO nRF52840, and that file says
which number came from where. Real boards have rounded corners, so the end
stops behind the Controller touch only the straight end edge, inset from the
corners: any corner up to about 2 mm, rounded or chamfered, seats fully.

### Fit to the Pedal Housing

These come from `pedal+model.FCStd`, the reference housing:

- The knockout is a hub 19.5 mm across and 10.5 mm deep (9 mm outside the
  wall plus the 1.5 mm wall). Its centre is 17.75 mm above the surface the
  Pedal stands on. Everything that turns as you screw the Holder in must stay
  inside that radius: the body, the lid's clips, the collar and any nut all
  do, with at least 0.5 mm to spare. A much bigger battery won't, and the
  script warns about it.
- The 7.5 mm shank stops well short of the hub's inner face, so it can't
  foul the floor.
- A locking nut, if you add one, goes **outside**, against the hub's face.
  Inside the housing the floor is level with the bottom of the knockout, so
  no nut could turn there.

If your knockout turns out to be a plain hole in a thin wall, this design
doesn't hold: comment on [#18](https://github.com/JebadiahParillo/MacroPedal/issues/18).

### Print the Holder

- **Holder** (either style): stands on its outer end with the thread
  pointing up, as exported. No supports needed: the collar rises at 45°, the
  end stops have a 45° foot and a 2 mm ledge, and the grooves are 45° Vs. Use
  a brim, because the part is tall (about 5 cm) on a small footprint.
  0.2 mm layers or finer, and three or more perimeters so the thread is
  solid.
- **Lid:** flat, lip and clips up.
- **End cap:** flat on its outer face, clips up.
- **Nut** (if any): flat. Its thread is countersunk on both faces, so either
  side can go first.
- PLA or PETG. PETG copes better with a car or a warm room, and its clips
  flex more before they crack.

### Assemble it

1. **Try the thread.** Screw the empty Holder into the knockout by its
   collar until it's snug with the body upright (the LED holes on top). With
   `--nut`, run the nut down to the collar first, and lock it against the hub
   once upright. Then take it out again.
2. **Wire the battery.** Solder the protected battery's leads to the
   Controller's BAT+ and BAT− pads, on its underside. Keep the joints flat,
   since there's only 1 mm between the Controller and the battery.
3. **Fit the Controller and battery.**
   - **Box:** from underneath, components up, tilt the Controller and push
     its USB-C receptacle into the end wall's opening from inside. Swing the
     other end up until it lies flat under the top wall, its end edge behind
     the two end stops. Fit the battery under it, leads at the outer end,
     with a 1 mm foam pad stuck on top, clear of the solder joints.
   - **Round:** do step 5 first, so the Pedal's wires are through the bore
     and soldered. Then stick the foam pad on the battery and slide the
     Controller (components up) and battery into the open end together, until
     the Controller's end edge meets the stops.

   The pad presses the Controller up against the top wall, so it can't drop
   away from the LED holes. The stops keep it in place when you push a cable
   in.
4. **Screw the Holder in** as in step 1.
5. **Wire the Pedal.** Open the Pedal Housing and feed the Pedal's two wires
   through the shank's bore into the space beyond the Controller's antenna
   end (round: out through the open end). Solder them to the Controller's pins
   (see the build guide for which). Wiring after screwing in means the wires
   don't get twisted.
6. **Close it.**
   - **Box:** press the lid on from underneath until both clips snap into
     their grooves. To open it, spread the clips, or lever it off through the
     notch at the collar end.
   - **Round:** push the end cap on, its USB-C opening over the receptacle,
     until the three clips snap into the ring groove. To open it, spread the
     clips.

Charge and flash through the USB-C opening. To reach the UF2 bootloader,
double-tap the reset button through its pinhole with a paperclip.

### Check the first print

The first box Holder was printed and almost fitted: the board didn't seat
past the old triangular corner stops (its corners are rounded) and the lid
didn't snap. Those are fixed, and the round style is new, so check these and
comment on [#18](https://github.com/JebadiahParillo/MacroPedal/issues/18):

- The shank runs into the knockout and holds the body upright without a nut.
- The Controller seats against the end stops, with its USB-C receptacle
  seated in the opening, and the battery fits under it.
- A USB-C cable plugs in fully.
- Both LEDs show through their pinholes, and a paperclip reaches the reset
  button.
- The lid (or end cap) snaps on, stays put, and comes off again.

## Smoke test

```bash
freecadcmd hardware/tests/smoke_test_thread_test_piece.py
```

It runs `make_thread_test_piece.py` headless into a temporary folder and
checks that:

- each stub is one valid, closed solid with an engraved label;
- the crests reach the specified diameter, and each thread is right-handed at
  the specified pitch;
- the 3MF, STL and STEP files are written, the STEP files read back as valid
  solids, and the 3MF and STL meshes are watertight.

It takes about a minute and exits non-zero on failure.

```bash
freecadcmd hardware/tests/smoke_test_holder.py
```

It runs `make_holder.py` headless for every thread with the default
battery; for 3 × 12 × 30, 5 × 20 × 30 and 4 × 22 × 40 mm batteries; with the
locking nut; and in the round style (default, with a nut, and with M20×1.5
and a 7 × 20 × 30 mm battery). For each one it checks that:

- the script runs without warnings and writes each part's 3MF, STL and STEP files;
  each STEP file reads back as one valid, closed solid lying on the print bed,
  and each 3MF and STL mesh is watertight;
- the shank's crests reach the thread's diameter, and any nut's thread clears
  the shank's root;
- the Controller (modelled from Seeed's dimensions) and the battery fit
  without touching the Holder, the lid or cap, or each other; a Controller
  with rounded corners (0.5 to 1.9 mm) seats fully, and the end stops catch
  it if it's pushed in;
- the lid's or cap's hooks reach into the body's groove without touching it;
- a USB-C plug and its overmould reach the receptacle, the LED and reset
  pinholes are clear, the wire bore is clear into the cradle, and the foam
  pad's gap stays within the fit;
- placed in `pedal+model.FCStd`, nothing but the shank enters the housing,
  the shank's crests bite into the hub along the thread that goes in, without
  passing its inner face, the parts that turn
  stay clear of the table, the LEDs are on top, and the antenna is over 2 cm
  outside the hub.

It takes a minute or two and exits non-zero on failure.

## Reusing the threads (for the Holder)

`pedalcad.threads` is the single source of thread data. `THREADS` maps a key
(`"M20x1.5"`, `"PG13.5"`, `"PG11"`, `"1/2NPT"`) to a `ThreadSpec`, and
`make_external_thread(spec, length, clearance)` returns a closed male thread
solid on the Z axis, base at z = 0, tip (with a lead-in chamfer) at z = length.
For a female thread, cut a solid made with a negative clearance. The Holder's
optional locking nut does this (`pedalcad/holder.py`), using the shank's own taper so
an NPT nut matches the shank where it sits.
