# MacroPedal

A wireless foot pedal that sends keyboard input to one computer, with behaviour configurable per game.

## Language

**Pedal**:
The physical momentary foot switch (an off-the-shelf heavy-duty footswitch) that the user steps on.
_Avoid_: switch, button

**Controller**:
The Seeed XIAO nRF52840 board wired to the Pedal; it reads presses and appears to the computer as a Bluetooth keyboard.
_Avoid_: board, MCU, device

**Holder**:
The 3D-printed plug that fills the Pedal housing's side knockout and carries the Controller and battery outside the metal housing, with the USB-C opening.
_Avoid_: case, enclosure, box

**Pedal Housing**:
The metal electrical box of the off-the-shelf Pedal that contains the switch.
_Avoid_: enclosure, case

**Gesture**:
A distinct way of operating the Pedal: Tap, Long Press, Double Press, or Triple Press.
_Avoid_: press type, trigger

**Action**:
What a Gesture causes the computer to receive. An Action is a Shortcut, a Sequence, a Hold, or a Media Key.

**Media Key**:
An Action that sends one consumer-control key (play/pause, next or previous track, volume up or down, mute).
_Avoid_: multimedia key, consumer key

**Hold**:
An Action that keeps a Shortcut pressed for exactly as long as the Pedal is down (e.g. push-to-talk). A Profile containing a Hold has no other Gestures.
_Avoid_: toggle, latch

**Shortcut**:
A single key plus zero or more held modifiers, sent once (e.g. Ctrl+Shift+M).
_Avoid_: macro, keystroke, hotkey

**Sequence**:
An ordered list of steps (Shortcuts, typed text, and Pauses) sent one after another (e.g. Enter, "/dance", Enter).
_Avoid_: macro, string, script

**Pause**:
A Sequence step that waits a set number of milliseconds before the next step, randomly varied by ±15% unless the Profile turns variation off.
_Avoid_: delay, sleep, wait

**Multi-press Window**:
How long the Controller waits after a release for another press before deciding which Gesture happened. Only applies when the Active Profile binds Double or Triple Press; otherwise a Tap fires immediately on the press (or on the release, if the Profile binds Long Press, since a press can't be known to be short until it ends).
_Avoid_: debounce, timeout

**Profile**:
A named set of Gesture → Action bindings for one game or application. Profiles are stored on the Controller.
_Avoid_: config, preset, mode

**Active Profile**:
The one Profile whose bindings the Controller is currently using. It persists across power loss.

**Default Profile**:
The Profile the Configurator activates when the foreground program matches no other Profile.
_Avoid_: fallback profile, base profile

**Game Match**:
The rule tying a Profile to a game: the game's executable name, usually picked from installed games rather than typed.
_Avoid_: trigger, binding, app filter

**Competitive Profile**:
A Profile flagged for games whose rules forbid one press producing several actions; it may contain only Shortcuts, Holds and Media Keys.
_Avoid_: safe mode, ranked mode

**Sleep**:
The Controller's powered-down state, entered after the Idle Timeout with no presses. The press that wakes it is dropped, never sent late.
_Avoid_: standby, off, hibernate

**Idle Timeout**:
The user-configurable time without presses after which the Controller enters Sleep.

**Profile Cycle**:
An optional, reserved press held 3 seconds or more that steps the Controller to the next Profile without the Configurator; the Controller's LED then blinks the new Profile's number. While it is on, a Long Press is recognised on its release, so a Profile Cycle never runs one. Hold Profiles never cycle, since there a long press is push-to-talk.
_Avoid_: mode switch

**Configurator**:
The desktop app (living in the system tray) that edits Profiles, sends them to the Controller, and switches the Active Profile to match the foreground game.
_Avoid_: GUI, app, tool

## Relationships

- A **Controller** reads exactly one **Pedal**
- A **Profile** binds each **Gesture** to at most one **Action**
- An **Action** is a **Shortcut**, a **Sequence**, or a **Hold**; a **Sequence** contains **Shortcuts**, text and **Pauses**
- The **Controller** stores many **Profiles** and has exactly one **Active Profile**; the **Configurator** may change which one is active
- The Controller, not the computer, produces every keystroke an Action sends

## Flagged ambiguities

- "macro" was used for both a single key combination and a multi-step series — resolved: **Shortcut** vs **Sequence**; "macro" is no longer a domain term (it survives only in the product name).
- "controller" means the XIAO board, not a game controller.
