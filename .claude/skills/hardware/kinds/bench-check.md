# Bench check

How you prove a hardware change works on the real thing.

## Without a test rig (the default)

Claude can't touch the hardware, so it writes the check and you run it.

1. Claude writes a short checklist for the change in the PR or ticket:
   setup (board, power, cables, firmware version), each step, and the
   expected result. Five to ten lines.
2. You run it and reply with pass or fail per line, plus a photo, a serial
   log or a measurement where it helps. `/visual-refine` reads photos.
3. Claude records the result as evidence on the PR or ticket. A fail becomes
   a bug: `/bug-hunt` with the log as the report.
4. Any step you've run three times is a candidate for scripting.

## With a test rig

A test rig is anything that lets a script drive the hardware and read the
result, so Claude can run the check itself. It can be as small as a board on
USB plus a script that flashes it, sends inputs over serial and checks the
replies. Bigger rigs add a USB relay or programmable supply for power
cycling, a logic analyser, or a second board that drives inputs.

1. Wrap it in one command (`scripts/bench`) that flashes, runs, compares and
   prints only failures.
2. Call it from `scripts/check --full` when the rig is attached; skip with a
   clear message when it isn't.
3. Keep flashing and power behind `ask` if anything moves or heats.
