# How Sequences play

A Sequence Action plays its steps (Shortcuts, typed text and Pauses) in order. The Controller core plays them without blocking: each tick sends at most one of the Sequence's HID reports, and the Pedal is read and Gestures are recognised as usual throughout. The code is `firmware/MacroPedal/src/core/SequencePlayer.{h,cpp}` and the tests are in `firmware/test/sequence_test.cpp`.

## Timing

Each key a Sequence presses (a Shortcut step, or one character of a text step) is:

1. sent down (a report with its modifier bitmask and key),
2. held for `Controller::kShortcutHoldMs` (40 ms),
3. released (an empty report),
4. followed by `Controller::kKeyGapMs` (40 ms) before the next step starts.

If a Shortcut's key is still down when the Sequence starts, it is released first, and the Sequence's first key follows `kKeyGapMs` later.

40 ms down and 40 ms up means a game that reads key state once per frame sees both the press and the release at 25 fps or more, and a repeated character (`ll`) arrives as two presses. Text is typed at about 12 characters per second, so a 128-character text step takes about 10 s.

A Pause lasts its number of milliseconds and starts after the previous key's gap, so Enter, Pause 500, Enter puts 540 ms between the first Enter's release and the second Enter's press. Every interval is measured from the tick on which the previous report was actually sent, so if the board's loop runs late (for example while it sends a BLE reply), a key is held longer, never shorter.

The Sequence ends when its last key is released. A trailing Pause is still waited out.

## Pause variation

Unless the Profile turns Pause variation off, each Pause lasts a random duration within ±15% of its setting, drawn once per Pause, uniformly, to the millisecond. A Pause of 1000 ms lasts 850–1150 ms. With variation off it lasts exactly its setting. Key hold and gap times are never varied.

The random numbers come from a `RandomSource` given to the Controller. On the XIAO it is the nRF52840's hardware RNG (through the SoftDevice). Tests use a seeded `XorShiftRandom`.

## Typed text uses a US keyboard layout

Each character of a text step is sent as the key, plus Shift where needed, that types it on a US keyboard layout. Printable ASCII is supported, plus newline (sent as Enter) and tab. Characters a US layout can't type (anything outside ASCII, and other control characters) are skipped.

If the computer is set to another layout, some characters come out differently. On a UK layout `"` and `@` swap, and on a German layout `y` and `z` swap, and `/` comes out as `-`. Use Shortcut steps for keys whose position matters.

## A Gesture while a Sequence plays

A Gesture recognised while a Sequence is still playing stops the Sequence and does nothing else. A key that was down is released at once.

- A stomp is how to cut a long Sequence short. A Sequence can run for minutes (64 steps with Pauses of up to 65 s each), and ignoring the Pedal for that long would feel broken.
- The Gesture's own Action is not run. It would land in the middle of half-typed text, for example inside an open chat box.
- It is not queued either: like the press that wakes the Controller, a press is never sent late.

The next Gesture after the stop runs its Action as usual.

## Profile changes

`PUT CONFIG`, `SET ACTIVE` and `RESET` load a new Active Profile. A Sequence still playing is stopped first, and a key that was down is released. Playback reads its steps from the decoded Active Profile without copying them, to save RAM.

## Idle Timeout and Sleep

A playing Sequence keeps the Controller busy, the same as a held Pedal, so Sleep is never requested in the middle of one. Playback doesn't count as Pedal activity, though: the Idle Timeout still counts from the last Pedal edge. If it has passed by the time the Sequence ends, Sleep is requested on the next tick. On USB power the board declines Sleep anyway (ADR 0002).

## Competitive Profiles

A Competitive Profile may not contain a Sequence. The Controller rejects such a configuration on `PUT CONFIG` with `ERR RULE`.
