# Configuration protocol (version 1)

The Configurator talks to the Controller with text commands. Over USB serial
(115200 baud) each command is one line ending in `\n` (a preceding `\r` is
ignored), and each command gets exactly one reply line. Lines that start with
`#` are diagnostics, not replies, and clients should skip them.

Replies start with `OK`, or with `ERR <CODE> <message>`, where the message is
meant for people.

| Command | Reply |
| --- | --- |
| `VERSION` | `OK VERSION protocol=1 firmware=<semver>` |
| `STATUS` | `OK STATUS active=<index> profiles=<count> battery=<percent or unknown> firmware=<semver>` |
| `GET CONFIG` | `OK CONFIG <base64 document>` |
| `PUT CONFIG <base64 document>` | `OK`, or an error; a rejected document changes nothing |
| `SET ACTIVE <index>` | `OK`, `ERR RANGE …` or `ERR FORMAT …` |
| `RESET` | `OK`; restores the out-of-box configuration |

A command that changes the configuration (`PUT CONFIG`, `SET ACTIVE`,
`RESET`) replies `ERR STORAGE …` if the change took effect but could not be
saved to flash. It will then be lost at the next power cut.

Profile indexes start at 0.

## Error codes

| Code | Meaning |
| --- | --- |
| `FORMAT` | The command or document is malformed (bad base64, truncated, trailing bytes). |
| `VERSION` | The document's format version is not the Controller's protocol version. |
| `LIMIT` | Over a limit: 32 Profiles, 64 steps per Sequence, 128 characters per text step, 255 bytes per Profile name or Game Match, 8 KB per document, or an over-long command line. |
| `RULE` | Breaks a Profile rule: a Sequence in a Competitive Profile, a Hold alongside other Gestures, no Profiles, or an Active or Default Profile that doesn't exist. |
| `RANGE` | `SET ACTIVE` names a Profile that doesn't exist. |
| `STORAGE` | The change is in use, but saving it to flash failed. |
| `UNKNOWN_COMMAND` | The command isn't recognised. |

The 8 KB document limit exists because the XIAO's internal filesystem is
about 28 KB, and a safe rewrite briefly needs two copies. It holds 32
Profiles of Shortcuts easily, but not every Sequence and text limit maxed out
at once.

## The configuration document

The document is binary and versioned. Its encoder, decoder and validator live
in `firmware/MacroPedal/src/core/Config.{h,cpp}`, which the Configurator
compiles in as well, so both sides apply the same rules. The byte layout is
described at the top of `Config.cpp`.

The Controller stores the document in flash whenever `PUT CONFIG`,
`SET ACTIVE` (to a different Profile) or `RESET` changes it, so the
configuration and the Active Profile survive power loss.

On first boot after upgrading from the prototype firmware, the Controller
converts the old `/macro_config.txt` (`MODIFIER,key`, where the modifiers are
`NONE` or any of `CTRL`, `SHIFT` and `ALT` joined with `+`) into the Default
Profile's Tap Shortcut. It deletes the old file only once the new
configuration is saved.

## Gesture timing

How the Controller reads a Profile's Gestures (see
`firmware/MacroPedal/src/core/GestureRecognizer.h`):

- **Multi-press Window**: 300 ms after a release by default. A Profile's
  `multiPressWindowMs` overrides it; 0 means the default. A press must arrive
  strictly inside the window to count towards a Double or Triple Press. The
  window is only used when the Profile binds Double or Triple Press.
- **Long Press**: a first press held 500 ms or more, when the Profile binds
  Long Press. It is sent at the 500 ms mark, while the Pedal is still down.
  Only the first press of a Gesture can become a Long Press.
- **Tap**: sent on the press itself when the Profile binds none of Long,
  Double or Triple Press. With only Long Press bound, it is sent on the
  release. Otherwise it is sent when the Multi-press Window closes.
- A Double or Triple Press is sent on its final press when no Gesture needing
  more presses is bound; otherwise when the window closes.
- A Gesture that is recognised but not bound sends nothing.
- Changing the Active Profile drops any Gesture still being decided.

## Power and battery

- **Idle Timeout** (`idleTimeoutMs` in the settings, 10 minutes by default):
  after this long with no Pedal activity, the Controller enters Sleep. The
  time counts from the last debounced press or release (or from boot), and
  never runs out while the Pedal is down, a Gesture is still being decided
  or a Shortcut's release is still to be sent. 0 means never Sleep.
  Configuration commands do not reset it.
- While USB power is present, the Controller stays awake so the serial port
  stays open (see `docs/adr/0002-no-sleep-on-usb-power.md`). Once USB is
  unplugged it sleeps at the next tick if the Idle
  Timeout has already passed.
- The press that wakes the Controller from Sleep is dropped, never sent late;
  so is a press already held at power-up. Only presses after its release
  count.
- `STATUS` reports `battery=<0-100>` from the battery voltage (sampled at
  boot and every minute), the same value as the BLE Battery Service. It
  reads close to 100 while charging.
