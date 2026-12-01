# OpenPedal

DIY Bluetooth foot pedal (XIAO nRF52840 firmware), a Windows Qt Configurator,
a 3D-printed Holder and an Inno Setup installer. Words: CONTEXT.md.
Decisions: docs/adr/.

# Commands
- Check everything: scripts/check (fast: scripts/check --quick; the Stop hook runs that)
- Firmware core tests only: cmake -S firmware/test -B build/host-tests && cmake --build build/host-tests && ctest --test-dir build/host-tests
- One firmware test: ctest --test-dir build/host-tests -R gesture_test
- Docs site tests: python3 -m unittest discover -s website/tests (needs website/requirements.txt)
- Firmware for the pedal (Windows): see the firmware job in .github/workflows/release.yml
- Configurator and its tests (Windows, MSVC): release\build-configurator.cmd
- Holder and its smoke tests (FreeCAD): freecadcmd hardware/make_holder.py [-- --style round]; hardware/tests/

# Rules
- Write the failing test first. Never delete, skip or weaken a test to make it pass.
- Show the command you ran and its output before saying something works.
- Use the simplest approach that passes the test; no unrequested abstractions.

# Hardware
- Flashing the pedal (arduino-cli upload, adafruit-nrfutil, copying a UF2)
  is behind `ask`. Never send RESET or FORGET to a real pedal without Jeb's OK.
- Behaviour host tests can't cover is checked by hand: docs/hardware-checklist.md.
  Record the bench result on the PR.
- The Controller core (firmware/OpenPedal/src/core) must stay C++11 with no
  exceptions or RTTI: the nRF52 toolchain compiles it, and so does the Configurator.

# Gotchas
- kFirmwareVersion (Version.h) and the Configurator's CMake VERSION must match
  the release tag vX.Y.Z.
- Changing the BLE name or HID descriptor means a paired PC must remove and
  re-pair the pedal (Windows caches it).
- The site deploys only by hand (Docs workflow, "deploy" ticked); see ADR 0006.

# Decisions made outside the repo
- Name: OpenPedal; USPTO trademark search clear on 2026-12-01 (ADR 0006 update).
- Releases, making the repo public and deploying the site wait for Jeb.

## Agent skills

### Issue tracker

Issues and specs are tracked as GitHub Issues on JebadiahParillo/OpenPedal, created with the `gh` CLI. See `docs/agents/issue-tracker.md`.

### Triage labels

Default vocabulary: `needs-triage`, `needs-info`, `ready-for-agent`, `ready-for-human`, `wontfix`. See `docs/agents/triage-labels.md`.

### Domain docs

Single-context: `CONTEXT.md` and `docs/adr/` at the repo root. See `docs/agents/domain.md`.
