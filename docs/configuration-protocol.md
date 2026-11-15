# Configuration protocol (version 1)

The Configurator talks to the Controller with text commands, over either of
two transports that carry exactly the same commands and replies:

- **USB serial** (115200 baud): each command is one line ending in `\n` (a
  preceding `\r` is ignored), and each command gets exactly one reply line.
  Lines that start with `#` are diagnostics, not replies, and clients should
  skip them.
- **Bluetooth LE**: a custom GATT service, described under
  [BLE transport](#ble-transport) below.

Send one command and wait for its reply before sending the next.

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
| `FORGET` | `OK`; then deletes every Bluetooth pairing (see below) |

A command that changes the configuration (`PUT CONFIG`, `SET ACTIVE`,
`RESET`) replies `ERR STORAGE …` if the change took effect but could not be
saved to flash. It will then be lost at the next power cut.

Profile indexes start at 0.

`FORGET` leaves the configuration alone. After sending its reply, the
Controller drops any BLE connection, deletes every bond, and advertises
again, so it can be paired with another computer. The computer it was paired
with should remove the Pedal from its Bluetooth devices too, or it will keep
trying to reconnect with its old keys.

## Error codes

| Code | Meaning |
| --- | --- |
| `FORMAT` | The command or document is malformed (bad base64, truncated, trailing bytes). |
| `VERSION` | The document's format version is not the Controller's protocol version. |
| `LIMIT` | Over a limit: 32 Profiles, 64 steps per Sequence, 128 characters per text step, 255 bytes per Profile name or Game Match, 8 KB per document, or an over-long command line. |
| `RULE` | Breaks a Profile rule: a Sequence in a Competitive Profile, a Hold alongside other Gestures, a Media Key the Controller doesn't support, no Profiles, or an Active or Default Profile that doesn't exist. |
| `RANGE` | `SET ACTIVE` names a Profile that doesn't exist. |
| `STORAGE` | The change is in use, but saving it to flash failed. |
| `UNKNOWN_COMMAND` | The command isn't recognised. |

The 8 KB document limit exists because the XIAO's internal filesystem is
about 28 KB, and a safe rewrite briefly needs two copies. It holds 32
Profiles of Shortcuts easily, but not every Sequence and text limit maxed out
at once.

## BLE transport

The Controller is a BLE peripheral named `MacroPedal`. Besides HID, Device
Information and Battery, it has one configuration service. The service's UUID
is in the scan response, so a client can find the Pedal by it.

| | UUID | Properties |
| --- | --- | --- |
| Configuration service | `979b09a5-916e-47ea-98fe-139533006b52` | |
| Command characteristic | `5d64ef6b-eb4e-44a2-a818-e85625bfe0c3` | Write, Write Without Response |
| Reply characteristic | `6ac8bfea-67a3-4911-a4b9-e248c6b6ee18` | Notify |

Both characteristics need an encrypted link: writing a command, or
subscribing to replies, on an unpaired connection fails with an
authentication error, which makes Windows (and most BLE tools) pair first.
So only a paired computer can reconfigure the Pedal or make it forget its
pairings.

### Messages and chunks

A command or a reply is sent as one **message**: a 2-byte little-endian
length, then that many bytes of the command or reply text (ASCII, with no line
ending). For example, `VERSION` is the 9 bytes `07 00 56 45 52 53 49 4F 4E`.

A message is split into **chunks** of at most *MTU − 3* bytes, where MTU is
the negotiated ATT MTU (23 by default, giving 20-byte chunks; the Controller
offers up to 247, giving 244-byte chunks). The client writes command chunks
to the Command characteristic, in order. The Controller sends reply chunks as
notifications of the Reply characteristic, in order. Only the first chunk of
a message starts with the length; the rest are plain continuation bytes, and
the last is usually shorter.

Chunk boundaries carry no meaning: each direction is a stream of messages.
A receiver reads the 2-byte length, then that many bytes, then the next
length. Read that way, a length split across two chunks, or two messages in
one chunk, also work, though the Controller never sends either.

Rules:

- **Subscribe first.** Enable notifications on the Reply characteristic
  before writing a command. A reply to a client that isn't subscribed is
  dropped.
- **One command at a time.** Wait for the whole reply before writing the
  next command.
- **Limits.** A command message may be as long as the longest `PUT CONFIG`
  line (10935 bytes). A longer one is read and thrown away whole, and gets
  `ERR LIMIT command line is too long`, like an over-long USB line. A reply
  is at most 10934 bytes (`OK CONFIG` with the largest document).
- **Stalls.** If more than 2 seconds pass between two bytes of one command
  message, the Controller drops the partial message, and the next chunk is
  read as the start of a new one. A disconnect drops it too. A client that
  gets no reply within a few seconds can therefore just send the command
  again.
- **Overrun.** Write Without Response has no flow control. If the client
  gets about 22 KB ahead of the Controller, chunks are lost. Commands
  complete before the loss still run; after it, the Controller discards
  everything until the client has been quiet for 2 seconds, then replies
  `ERR LIMIT command line is too long` once and reads afresh. Writes with
  response can't overrun.
- **Sleep.** On battery, the Idle Timeout still runs while configuring over
  BLE (configuration commands are not Pedal activity; see
  `docs/adr/0002-no-sleep-on-usb-power.md`), so a transfer can be cut off by
  Sleep. A client should treat a dropped link as a failed command.
- **Speed.** While commands are arriving, the Controller turns off its
  power-saving slave latency, and restores it 5 seconds after the last
  write. The first write after a quiet spell may wait up to about half a
  second.

The framing is implemented in
`firmware/MacroPedal/src/core/ChunkFramer.{h,cpp}` (portable C++11), which
the Configurator can compile in, as it does `Config.cpp`.

## The configuration document

The document is binary and versioned. Its encoder, decoder and validator live
in `firmware/MacroPedal/src/core/Config.{h,cpp}`, which the Configurator
compiles in as well, so both sides apply the same rules. The byte layout is
described at the top of `Config.cpp`.

### Media Keys

A Media Key Action stores one consumer-control usage (HID Usage Tables,
Consumer page 0x0C). The Controller accepts only these; a put with any other
usage is rejected with `ERR RULE`:

| Media Key | Usage |
| --- | --- |
| Play/pause | `0x00CD` |
| Next track | `0x00B5` |
| Previous track | `0x00B6` |
| Volume up | `0x00E9` |
| Volume down | `0x00EA` |
| Mute | `0x00E2` |

The Controller presses the key with a consumer-control report and releases
it 40 ms later, as it does a Shortcut's keys. Competitive Profiles may hold
Media Keys.

### The out-of-box configuration

A new Controller, and one after `RESET`, has one Profile, the Default
Profile, named `Default`, with media controls:

| Gesture | Action |
| --- | --- |
| Tap | Media Key play/pause |
| Double Press | Media Key next track |
| Long Press | Media Key mute |
| Triple Press | nothing |

Because Double Press and Long Press are bound, a Tap is sent when the
Multi-press Window closes (see [Gesture timing](#gesture-timing)), not on the
press.

The Controller stores the document in flash whenever `PUT CONFIG`,
`SET ACTIVE` (to a different Profile) or `RESET` changes it, so the
configuration and the Active Profile survive power loss.

On first boot after upgrading from the prototype firmware, the Controller
converts the old `/macro_config.txt` (`MODIFIER,key`, where the modifiers are
`NONE` or any of `CTRL`, `SHIFT` and `ALT` joined with `+`) into the Default
Profile's Tap Shortcut. It deletes the old file only once the new
configuration is saved.

The migrated Default Profile binds that Tap and nothing else: its media
controls (Double Press next track, Long Press mute) are dropped. That keeps
the prototype's behaviour. The Shortcut is still sent the moment the Pedal
goes down, with no Multi-press Window to wait for, and holding the Pedal
doesn't send mute. `RESET` brings the media controls back.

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
