# Hardware checklist

Behaviour the host tests can't cover (the BLE stack, GPIO, flash, Sleep and wake, the battery ADC) is checked by hand on a Controller after flashing. Record the date, firmware version and result next to each item when you run it.

## Power and battery (ticket 07)

Run these on battery, with the USB cable unplugged: the Controller stays awake while USB power is present (see `docs/adr/0002-no-sleep-on-usb-power.md`). For a quick run, first set a short Idle Timeout (for example 30 s) with `PUT CONFIG`.

- [ ] **Sleep after the Idle Timeout.** Leave the Pedal alone. After the Idle Timeout the LEDs go dark and Windows shows the Pedal disconnected.
- [ ] **No Sleep while held.** Hold the Pedal down for longer than the Idle Timeout. The Controller stays connected; it Sleeps one Idle Timeout after the release.
- [ ] **Wake and reconnect.** With the Controller asleep, press the Pedal. It reconnects to Windows within a few seconds.
- [ ] **The waking press is dropped.** With a text editor focused, wake the Controller with a Tap. Nothing is typed, even after it reconnects. The next Tap types its Shortcut.
- [ ] **The waking press is dropped with Long Press bound.** Same, with a Profile binding Long Press, holding the waking press for more than 1 s. Nothing is typed.
- [ ] **Battery in Windows.** Settings → Bluetooth & devices shows a battery percentage for MacroPedal that roughly matches the cell (about 100% at 4.2 V, about 50% at 3.84 V).
- [ ] **Battery in `STATUS`.** Over USB, `STATUS` replies `battery=<percent>`, the same value Windows shows (close to 100 while charging).
- [ ] **Idle current.** Measure the battery current in each state and record it below.

| State | Current | Measured on |
| --- | --- | --- |
| Sleep (System OFF) | not yet measured | |
| Connected, idle | not yet measured | |
| Advertising | not yet measured | |

Expect Sleep to be a few µA: the battery-sense divider alone draws about 3 µA, because its enable pin (P0.14) is held LOW at all times to protect the ADC pin (P0.31), as Seeed recommends.
