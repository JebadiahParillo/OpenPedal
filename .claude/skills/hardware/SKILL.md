---
name: hardware
description: Extra steps for work that involves hardware: 3D-printed or machined parts, PCBs, firmware on a board, or desktop apps that talk to a device. Loads one page per kind.
---

# Hardware

Hardware stacks on any track (small feature, big feature, bug, new
application). The track's steps still apply; this adds the checks software
can't give you.

1. Ask which kinds are involved, if not clear. Read only those pages:
   - 3D-printed, machined or laser-cut parts, CAD: `${CLAUDE_SKILL_DIR}/kinds/parts.md`
   - PCB design (KiCad or other EDA): `${CLAUDE_SKILL_DIR}/kinds/pcb.md`
   - Firmware on a microcontroller: `${CLAUDE_SKILL_DIR}/kinds/firmware.md`
   - Desktop or mobile app talking to a device (Qt, serial, USB, BLE):
     `${CLAUDE_SKILL_DIR}/kinds/device-app.md`
   - Something else: follow the rules below and add a new page to `kinds/`.
2. Every hardware change ends with a **bench check**: how you know it works
   on the real thing. Read `${CLAUDE_SKILL_DIR}/kinds/bench-check.md` for how
   to run one with or without a test rig.

## Rules for every kind

- **Measure, don't assume.** Every dimension, pin and rating comes from a
  datasheet, listing or calipers, with its source noted. `/verify-reality`
  before defaults ship.
- **Parameters, not magic numbers.** Every dimension or pin is a named value
  with a sensible default.
- **Cheapest test first.** A test print, a breadboard, a host-side unit test
  before the full part, board or flash.
- **Physical actions are gated.** Flashing, ordering boards, starting a print
  or powering anything that moves or heats is an `ask` permission, never part
  of an unattended run.
- **Every board-only bug becomes a test** (host or bench) before it's fixed.
