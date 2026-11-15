# Hardware

FreeCAD models and scripts for MacroPedal's printed parts. Licensed under
CERN-OHL-P v2 ([LICENSE](LICENSE)).

| Path                          | What it is                                                 |
| ----------------------------- | ---------------------------------------------------------- |
| `pedal+model.FCStd`           | Reference model of the Pedal Housing (97 × 106 × 48 mm)    |
| `seeed+holder.FCStd`          | Early, unfinished hand-drawn Holder                        |
| `make_thread_test_piece.py`   | Generates the thread test piece (STL + STEP)               |
| `pedalcad/threads.py`         | Thread specs and thread geometry, shared with the Holder   |
| `pedalcad/labels.py`          | Engraved text labels                                       |
| `pedalcad/thread_test_piece.py` | Builds and exports the test piece                        |
| `tests/`                      | Headless smoke test                                        |

The scripts need FreeCAD 1.0 or later and run headless with `freecadcmd`
(on Windows: `C:\Program Files\FreeCAD 1.1\bin\freecadcmd.exe`). Commands below
run from the repo root.

## Thread test piece

The Pedal Housing's side knockout is threaded, but the thread isn't known. It
measures about 19.5 mm across, which fits several common conduit and gland
threads. The test piece is four stubs, one per candidate:

| Stub label  | Thread                           | Pitch    | Notes                         |
| ----------- | -------------------------------- | -------- | ----------------------------- |
| `1/2 NPT`   | ½" NPT, 60°, tapered 1:16        | 1.814 mm | US conduit / pipe             |
| `M20 x1.5`  | M20×1.5 ISO metric fine, 60°     | 1.5 mm   | Holder default until decided  |
| `PG 13.5`   | PG13.5 (DIN 40430), 80°          | 1.41 mm  | European cable glands         |
| `PG11`      | PG11 (DIN 40430), 80°            | 1.41 mm  | European cable glands         |

Each stub is a 27 mm hex flange with 9 mm of male thread on top. The thread's
name is engraved in its tip.

### Generate the files

```bash
freecadcmd hardware/make_thread_test_piece.py
```

This writes to `hardware/out/` (git-ignored):

- `thread-test-piece.stl` / `.step`: all four stubs on one plate
- `thread-test-<thread>.stl` / `.step`: each stub on its own

Options go after `--pass`, for example a looser fit for a printer that runs
tight:

```bash
freecadcmd hardware/make_thread_test_piece.py --pass --clearance 0.4 --out hardware/out
```

`--clearance` is the diametral allowance in mm subtracted from every male
thread (default 0.3).

The generated files are not committed. The release build ([#19](https://github.com/JebadiahParillo/MacroPedal/issues/19)) runs the
script and attaches the STL/STEP files to the GitHub release.

### Print it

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

## Smoke test

```bash
freecadcmd hardware/tests/smoke_test_thread_test_piece.py
```

It runs `make_thread_test_piece.py` headless into a temporary folder and
checks that:

- each stub is one valid, closed solid with an engraved label;
- the crests reach the specified diameter, and each thread is right-handed at
  the specified pitch;
- the STL and STEP files are written, the STEP files read back as valid
  solids, and the STL meshes are watertight.

It takes about a minute and exits non-zero on failure.

## Reusing the threads (for the Holder)

`pedalcad.threads` is the single source of thread data. `THREADS` maps a key
(`"M20x1.5"`, `"PG13.5"`, `"PG11"`, `"1/2NPT"`) to a `ThreadSpec`, and
`make_external_thread(spec, length, clearance)` returns a closed male thread
solid on the Z axis, base at z = 0, tip (with a lead-in chamfer) at z = length.
For a female thread, such as the Holder's locking nut, the intended approach is
to cut a solid made with a negative clearance (not yet exercised by a test).
