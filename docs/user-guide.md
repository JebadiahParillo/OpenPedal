# User guide

How to set up and use a built OpenPedal. To build one, see the
[build guide](build-guide.md). The words in capitals (Pedal, Gesture, Action,
Profile and so on) are defined in [CONTEXT.md](../CONTEXT.md).

## How it works

- The **Controller** stores up to 32 **Profiles**, usually one per game. Each
  Profile binds the four **Gestures** to **Actions**.
- The Controller types everything itself, as a genuine Bluetooth keyboard. The
  **Configurator** only edits the Profiles and chooses which one is the
  **Active Profile**. It never sends keystrokes to your games
  ([ADR 0001](adr/0001-profiles-live-on-controller.md)).
- The Pedal keeps working without the Configurator: the Active Profile is
  saved on the Controller, through power loss and Sleep.

### Gestures

| Gesture | How |
| --- | --- |
| **Tap** | A short press. |
| **Long Press** | A first press held for 500 ms or more. It fires at the 500 ms mark, while your foot is still down. |
| **Double Press**, **Triple Press** | Two or three presses, each starting within the **Multi-press Window** (300 ms by default) of the previous release. |

A Tap fires the moment the Pedal goes down if the Active Profile binds nothing
else. Binding a Double or Triple Press makes every Tap wait for the
Multi-press Window to close, so leave them unbound in games where a Tap must
be instant. The exact rules are in
[configuration-protocol.md → Gesture timing](configuration-protocol.md#gesture-timing).

### Actions

| Action | What it sends |
| --- | --- |
| **Shortcut** | One key with any of Ctrl, Shift, Alt and Win, once (e.g. Ctrl+Shift+M, F13). |
| **Sequence** | Up to 64 steps of Shortcuts, typed text (up to 128 characters per step) and **Pauses**, one after another (e.g. Enter, `/dance`, Enter). Pauses vary by ±15% unless the Profile turns that off. A Gesture while a Sequence plays stops it. See [sequences.md](sequences.md). |
| **Hold** | A Shortcut kept pressed for exactly as long as your foot is down, for push-to-talk. A Profile with a Hold has no other Gestures, so the key goes down the instant your foot does. |
| **Media Key** | Play/pause, next track, previous track, volume up, volume down or mute. |

There are no turbo, rapid-fire or auto-repeat Actions, on purpose.

**Typed text assumes a US keyboard layout.** The Controller types each
character as the key that produces it on a US layout. If Windows is set to
another layout, some characters come out differently (on a UK layout `"` and
`@` swap). The Configurator refuses characters a US layout can't type. For
keys whose position matters, use Shortcut steps instead of text.

## The Configurator

Install it as described in the
[build guide](build-guide.md#7-install-the-configurator). It lives in the
system tray. Click the tray icon to open its window; right-click it for
**Start with Windows** and **Quit**. Closing the window leaves it running in
the tray.

### Connect

- **Bluetooth:** pair the Pedal with Windows first (see the
  [build guide](build-guide.md#6-pair-it-with-windows)), and press it to wake
  it. Choose **Bluetooth** and click **Connect**.
- **USB:** plug the Controller in, choose **USB**, pick its serial port (use
  **Refresh** if it isn't listed) and click **Connect**. Use this if Bluetooth
  isn't available.

The Configurator remembers the choice, connects again at its next launch, and
retries every minute after the link drops. **Disconnect** stops that until
the next **Connect**.

The status panel shows the connection, the battery level, the Active Profile
and the Controller's firmware version. If the firmware speaks a protocol
version the Configurator doesn't, the panel says which one to update.

The Configurator never waits forever: a Pedal that is asleep or out of range
gives up within 30 s with a message saying so. A Pedal on battery can Sleep
while you edit. Your unsaved edits are kept: press the Pedal, click
**Connect**, and save.

### Edit Profiles

1. In the **Profiles** tab, pick a Profile, or add one with **+**. **⧉**
   duplicates (without its Game Match), **▲**/**▼** reorder, and the bin
   deletes.
2. Give it a name, and choose an Action for each Gesture. A Sequence is built
   from a step list: **+ Shortcut**, **+ Text** and **+ Pause**.
3. Optionally, untick **Vary Sequence Pauses** for exact timing, or set the
   Profile's own **Multi-press Window**.
4. Click **Save to Controller**. **Discard changes** goes back to what the
   Controller holds.

The Configurator refuses an edit the Controller would reject, and says why,
as you make it: over the limits (32 Profiles, 64 steps, 128 characters), a
Sequence in a Competitive Profile, or a Hold beside another Gesture.

### Tie a Profile to a game

A Profile's **Game Match** is the name of the program that runs while you
play, for example `cs2.exe`.

- **Choose game…** lists your installed Steam games, from every Steam library.
  Check **Runs as** if a game has several executables: the first is the best
  guess.
- **Browse for .exe…** takes any program, for games from other stores.
- **Clear** removes the Game Match.

Save to the Controller. From then on, whenever a program comes to the front
and stays there for half a second, the Configurator makes the first Profile
whose Game Match is its executable name (ignoring letter case) the Active
Profile. If no Profile matches, it activates the **Default Profile**.
Automatic switching needs the Configurator running and connected.

### Settings

The **Settings** tab holds:

- **Idle Timeout**, in minutes (0 = Never; 10 by default). On battery, the
  Controller Sleeps after this long without a press.
- **Profile Cycle** (off by default).
- **Default Profile**: the Profile activated when no Game Match applies. A
  new Controller's only Profile, `Default`, is a media remote: Tap =
  play/pause, Double Press = next track, Long Press = mute.
- **Start with Windows** (the same setting as in the tray menu).
- **Forget pairing…** (see below).

Click **Save to Controller** to send the first three to the Controller.

## Competitive Profiles

Some games' rules ban one press producing several actions, even from
hardware: CS2 (since its August 2024 automation rule), FACEIT titles, and
Blizzard's titles ("one press, one action"). Tick **Competitive Profile** on the
Profile for any game like that, and check the game's current rules yourself.

- A Competitive Profile can hold only Shortcuts, Holds and Media Keys. The
  Configurator refuses a Sequence in it, and the Controller rejects one too.
- A Shortcut is one key combination, sent once. A Hold is push-to-talk. Both
  are what a normal keyboard key does.

The Pedal is a real Bluetooth keyboard, and the Configurator never injects
input, opens a game's process or installs a driver. That is what anti-cheat
software looks for. But a game's rules are about what one press does, not
how it was sent, which is why Competitive Profiles exist.

## Profile Cycle

Profile Cycle lets you change Profiles without the Configurator. Turn it on
in the **Settings** tab and save.

- Hold the Pedal down for **3 seconds or more**. The Controller steps to the
  next Profile (after the last, back to the first), and the green LED blinks
  the new Profile's number.
- Each hold steps once, however long it lasts.
- While Profile Cycle is on, a Long Press fires on its release rather than at
  500 ms, so a Profile Cycle never runs one.
- A Hold Profile never cycles, because there a long press is push-to-talk.
- With the Configurator running, automatic switching leaves a cycled Profile
  alone until a different program comes to the front.

## Battery and Sleep

> **Not yet checked on hardware in 1.0.** Running on battery, Sleep and wake,
> and the battery level have host tests but haven't been checked on a real
> Pedal with a battery fitted. That check is planned for 1.1. Without a
> battery, the reported level means nothing.

- The Controller charges from its USB-C port. While USB power is present it
  never Sleeps ([ADR 0002](adr/0002-no-sleep-on-usb-power.md)).
- On battery, it Sleeps after the Idle Timeout without a press. Press the
  Pedal to wake it. **The press that wakes it is dropped**, never sent late,
  so press again once it has reconnected (a few seconds).
- The battery level shows in the Configurator's status panel and tray
  tooltip, and in Windows' Bluetooth settings. The Configurator warns once
  when it drops below 20%.

## Move the Pedal to another computer

1. In the Configurator, open **Settings** and click **Forget pairing…**, then
   confirm. (Over USB serial, the `FORGET` command does the same.) The
   Controller deletes every Bluetooth pairing. Its Profiles are kept.
2. On the old computer, remove **OpenPedal** in **Settings → Bluetooth &
   devices**. The Configurator offers a button that opens that page.
3. Pair it with the new computer.

## Troubleshooting

- **Shortcuts work but Media Keys do nothing:** Windows is using a stale HID
  descriptor. Remove OpenPedal in **Settings → Bluetooth & devices** and
  pair it again (see the
  [build guide](build-guide.md#remove-and-pair-again-after-a-firmware-update)).
- **Some typed characters are wrong:** Windows isn't on a US keyboard layout.
- **A Tap feels late:** the Active Profile binds Double or Triple Press, so
  each Tap waits for the Multi-press Window. Unbind them, or shorten the
  Profile's Multi-press Window.
- **The Configurator says Bluetooth isn't available:** it is a MinGW build.
  Install the release, or build with MSVC
  ([developing.md](developing.md#configurator)), or connect over USB.
- **The Pedal doesn't answer:** it may be asleep. Press it and click
  **Connect**.
- **Back to the out-of-box Profile:** send `RESET` over USB serial (115200
  baud). It replaces every Profile with the out-of-box `Default` Profile. The
  commands are in [configuration-protocol.md](configuration-protocol.md).
