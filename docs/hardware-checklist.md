# Hardware checklist

Behaviour the host tests can't cover (the BLE stack, GPIO, flash, Sleep and wake, the battery ADC) is checked by hand on a Controller after flashing. Record the date, firmware version and result next to each item when you run it.

## First build

Run these on every newly built pedal, in order. They are the acceptance test
for the [build guide](build-guide.md); the sections after them go deeper into
each feature.

### UF2 flashing

- [ ] **Bootloader drive.** With the Controller on USB, double-tap the reset
  button (through the Holder's pinhole, with a paperclip). A USB drive named
  `XIAO-SENSE` or similar appears.
- [ ] **Flash.** Copy the release's `MacroPedal-firmware-<version>.uf2` onto it.
  The drive disappears and the Controller restarts by itself.
- [ ] **Version.** Connect the Configurator over USB. The status panel shows
  the release's firmware version and no protocol warning. (Or send `VERSION`
  over USB serial at 115200 baud.)

### Pairing

- [ ] **Pair.** Press the Pedal to wake it, then in Windows open **Settings →
  Bluetooth & devices → Add device → Bluetooth** and choose **MacroPedal**. It
  pairs and shows as connected.
- [ ] **Out-of-box Profile.** With music playing, a Tap pauses it (about 0.3 s
  after the foot lifts), a Double Press skips to the next track, and a Long
  Press mutes.
- [ ] **Re-pair.** Remove MacroPedal from Bluetooth & devices and pair it
  again. Media Keys and Shortcuts both still work.
- [ ] **Configurator over Bluetooth.** In the installed Configurator choose
  **Bluetooth** and **Connect**. The status panel shows the connection, the
  battery, the Active Profile and the firmware version.
- [ ] **Reconnect after Sleep.** Unplug USB, let the Controller Sleep,
  then press the Pedal. It reconnects to Windows within a few seconds without
  pairing again.

### Typing in a game

- [ ] **Shortcut in a game.** Make a Profile whose Tap is a Shortcut the game
  uses (for example a modifier combination such as Ctrl+Shift+M), set its Game
  Match with **Choose game…**, and save. Start the game: the Configurator
  activates that Profile, and a Tap triggers the bind in game, once.
- [ ] **Switch back.** Alt-Tab to the desktop: the Default Profile becomes
  active again within a second or so.
- [ ] **Sequence in chat.** Bind a Sequence (Enter, `/dance`, Enter) on a
  Gesture and trigger it in the game's chat. It arrives complete, with no
  missing or doubled characters.
- [ ] **Push-to-talk.** A Hold Profile keeps its key down exactly as long as
  the Pedal is down (in Discord or the game's voice chat).

### Sleep and wake

On battery: unplug the USB cable (the Controller never Sleeps on USB power).

- [ ] **Sleep.** Set the Idle Timeout to 1 minute in the Configurator's
  **Settings** tab and save. Leave the Pedal alone: after about a minute the
  Controller Sleeps, Windows shows it disconnected, and the Configurator shows
  "Not connected" without freezing.
- [ ] **Wake, press dropped.** With a text editor focused, press the Pedal.
  The Controller wakes and reconnects within a few seconds, and nothing is
  typed for that press. The next press works.
- [ ] **Never.** Set the Idle Timeout to Never (0) and save: it stays awake.

### Battery reading

- [ ] **Windows.** **Settings → Bluetooth & devices** shows a battery
  percentage for MacroPedal.
- [ ] **Configurator.** The status panel and the tray tooltip show about the
  same percentage. It updates within 5 minutes.
- [ ] **Charging.** Plugged into USB, the reading rises towards 100%.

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

## Profile Cycle (ticket 08)

First use the Configurator to make three Profiles (Profile 1 the out-of-box media Profile, the others tapping something easy to see, such as a letter). Then turn Profile Cycle on in the Configurator's **Settings** tab and save. Or, over USB serial, send `GET CONFIG`, copy the base64 after `OK CONFIG `, and set bit 0 of byte 7 (the settings flags):

```
python -c "import base64,sys; b=bytearray(base64.b64decode(sys.argv[1])); b[7]|=1; print('PUT CONFIG '+base64.b64encode(b).decode())" <base64>
```

Send the printed line; the reply is `OK`.

- [ ] **Off by default.** Before the change (or after `RESET`), holding the Pedal 5 s mutes at about half a second and changes nothing else: `STATUS` still says `active=0`, and the LED stays dark.
- [ ] **Cycle and blink.** With Profile Cycle on, hold the Pedal about 3 s. The green LED blinks twice (Profile 2), serial prints `# Profile Cycle: Profile 2`, and `STATUS` says `active=1`. A Tap now sends Profile 2's Shortcut.
- [ ] **No mute on a Cycle.** During that 3 s hold in the media Profile, the computer is not muted (no Long Press). Releasing it sends nothing either.
- [ ] **Long Press still works.** In the media Profile, hold about 1 s and let go: the computer mutes (or unmutes) on the release (not while still held).
- [ ] **Wrap-around.** Hold 3 s twice more: the LED blinks 3 times, then once, and `STATUS` is back to `active=0`.
- [ ] **Saved.** Cycle to Profile 2, power-cycle the Controller (or let it Sleep and wake it): `STATUS` still says `active=1`.
- [ ] **One step per hold.** Hold for 10 s: it steps one Profile and blinks once.
- [ ] **Hold Profiles stay put.** Make the active Profile a Hold (push-to-talk) Profile and hold the Pedal 5 s: the key is held the whole time and the Profile does not change. (Leave it with the Configurator, or `SET ACTIVE`.)
- [ ] **Configurator saves keep it.** After a Cycle, save an edit in the Configurator: the Controller stays on the cycled Profile, and Profile Cycle stays on.

## Media Keys and the Default Profile (ticket 06)

Windows caches a Bluetooth device's HID descriptor when it pairs. Media Keys use the consumer-control report that Bluefruit's HID descriptor already included, so the descriptor should be unchanged; still, start this run from a fresh pairing so a stale cache can't hide a problem. Remove MacroPedal in Settings → Bluetooth & devices, send `FORGET` over USB, and pair again. Then send `RESET` over USB, so the Controller has the out-of-box Default Profile.

Play some music in a player that follows the media keys (Spotify, or a browser playing YouTube). Windows shows its media overlay when a Media Key arrives.

- [ ] **Tap is play/pause.** A Tap pauses the music, about 0.3 s after the foot lifts (the Multi-press Window). Another Tap resumes it.
- [ ] **Double Press is next track.** A quick double press skips to the next track, once.
- [ ] **Long Press is mute.** Holding the Pedal for half a second mutes the system volume (the volume overlay shows muted) while the foot is still down. Lifting the foot does nothing more. Another Long Press unmutes.
- [ ] **No typing.** With a text editor focused, none of the above types anything.
- [ ] **Other Media Keys.** With `PUT CONFIG`, bind Tap to previous track (`0x00B6`), volume up (`0x00E9`) and volume down (`0x00EA`) in turn. Each does what it says, once per Tap, with no auto-repeat.
- [ ] **Re-pairing.** If Shortcuts work but Media Keys do nothing, remove the device and pair again, and record here that it was needed.

## Hold (ticket 05)

Set up a Profile whose only Action is a Hold (for example Ctrl+M on Tap) with `PUT CONFIG`, and make it the Active Profile.

- [ ] **Push-to-talk in Discord.** In Discord, set Input Mode to Push to Talk and bind the same Shortcut. While the Pedal is down, the microphone indicator stays lit; it goes off as soon as the foot lifts. There is no noticeable delay on the press.
- [ ] **Long hold.** Hold the Pedal for a minute: Discord keeps transmitting the whole time, and stops on release.
- [ ] **Profile change mid-hold.** While holding, send `SET ACTIVE` to another Profile over USB. Discord stops transmitting at once, and lifting the foot types nothing.
- [ ] **Disconnect mid-hold.** While holding, turn the computer's Bluetooth off, then on. Discord is not left transmitting, and after reconnecting the key is not pressed again until the next press.
- [ ] **No Sleep while held.** On battery with a short Idle Timeout, hold the Pedal past it: the Controller stays connected and transmitting; it Sleeps one Idle Timeout after the release.
- [ ] **The waking press is dropped.** With the Controller asleep, press and hold the Pedal to wake it. Discord does not transmit, even after it reconnects; the next press does.

## BLE configuration and Forget pairing (ticket 09)

These test the service below the Configurator, with a generic BLE tool such as nRF Connect (phone or desktop), or a script using Python `bleak`. The Controller takes one connection at a time, so first disconnect it from the computer (turn the computer's Bluetooth off for a moment). Commands are written as hex: the 2-byte little-endian length, then the ASCII text (see `docs/configuration-protocol.md`).

- [ ] **Advertised service.** A scan shows MacroPedal with service `979b09a5-916e-47ea-98fe-139533006b52` in its scan response.
- [ ] **Pairing required.** Connect and enable notifications on the Reply characteristic (`6ac8bfea-…`). The tool asks to pair (bond); accept.
- [ ] **MTU.** Request MTU 247 (nRF Connect has a Request MTU option); the tool reports 247.
- [ ] **VERSION over BLE.** Write `07 00 56 45 52 53 49 4F 4E` to the Command characteristic (`5d64ef6b-…`). A notification arrives with the 2-byte length, then `OK VERSION protocol=1 firmware=…`.
- [ ] **GET CONFIG at the default MTU.** On a fresh connection without requesting a bigger MTU (20-byte chunks), write `0A 00 47 45 54 20 43 4F 4E 46 49 47` (`GET CONFIG`). The notifications, joined and stripped of the length, are the same `OK CONFIG …` line USB returns.
- [ ] **Large configuration over BLE.** With a script, PUT a configuration of 32 Profiles with long Sequences, then GET it back: it matches byte for byte. Do it at MTU 23 and at 247, and note how long each takes.
- [ ] **Stall recovery.** Write only `07 00 56 45`, wait 3 s, then write the whole `VERSION` message. Exactly one reply arrives, for `VERSION`.
- [ ] **USB unchanged.** Over USB serial, `VERSION`, `STATUS`, `GET CONFIG` and `PUT CONFIG` behave as before, including while a BLE client is connected.
- [ ] **FORGET over USB.** With the Pedal paired and connected to computer A, send `FORGET` over USB. The reply is `OK`, then `# Forgetting all Bluetooth pairings`, and computer A shows the Pedal disconnected. Remove the Pedal from computer A's Bluetooth devices, then pair it with computer B: it pairs, and a Tap types on B. The configuration is unchanged (`GET CONFIG`).
- [ ] **FORGET over BLE.** Paired with nRF Connect, write `06 00 46 4F 52 47 45 54` (`FORGET`). The `OK` notification arrives before the link drops, and reconnecting needs a fresh pairing (delete the bond in the tool first).
- [ ] **Bonds survive otherwise.** Without FORGET, power-cycle the Controller: it reconnects to the paired computer without pairing again.

## Sequences (ticket 04)

Put a configuration whose Default Profile binds Tap to the Sequence Enter, text `/dance`, Enter (with the Configurator, or `PUT CONFIG`). Set Windows to a US keyboard layout: typed text assumes one (see `docs/sequences.md`).

- [ ] **Typed in a text field.** Focus a single-line chat box that opens on Enter (a game's chat, or a browser text field). A Tap types `/dance` and sends it: Enter, `/dance`, Enter, with no missing or doubled characters.
- [ ] **Shifted characters and repeats.** Change the text to `Hello, World! 100%` and Tap in a text editor. It arrives exactly, including the double `l`, `0` and the shifted `H`, `W`, `!` and `%`.
- [ ] **In a game.** In a game's chat, the whole Sequence arrives with no dropped keys (each key is held 40 ms and released for 40 ms).
- [ ] **Pause variation.** Add a 2000 ms Pause before the last Enter. Over several Taps the time from `/dance` appearing to the message being sent varies by a few hundred ms. With the Profile's Pause variation off it is the same every time.
- [ ] **Stopping a Sequence.** With a long Pause (for example 10 s) in the Sequence, Tap again during the Pause. The rest of the Sequence is not sent, and the next Tap starts it from the beginning.
- [ ] **Other layouts.** Switch Windows to another layout (for example UK) and Tap: some characters come out differently, as `docs/sequences.md` describes.
