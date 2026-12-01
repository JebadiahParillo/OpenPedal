# Firmware

1. CLAUDE.md lists the build, flash and test commands, the target chip and
   board, and the reserved resources (timers, pins, DMA channels, flash
   regions) that generated code must not touch.
2. Keep logic that doesn't need the board in host-side unit tests; they run
   in `scripts/check --quick` on every turn.
3. Build in CI for every target, so a change can't break a board you didn't
   build locally.
4. Flashing is an `ask` permission. Firmware that drives motors, heaters or
   safety functions is never flashed by an unattended run.
5. Paste compiler, linker and fault output verbatim. For a hard fault,
   capture registers and the stack before guessing.
6. Bench check: the steps in `bench-check.md`, scripted if you have a rig.
