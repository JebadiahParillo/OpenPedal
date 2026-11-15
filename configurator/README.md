# Configurator

The Qt 6 (C++ and QML) desktop app that edits the Profiles stored on the
Controller. This first version connects over USB, lists
the Profiles, and edits each Profile's Tap Shortcut (any of Ctrl, Shift, Alt
and Win plus one key). Bluetooth, the full Profile editor, the Steam game
picker, the tray icon and automatic switching come in later tickets.

## Layout

| Path | What it is |
| --- | --- |
| `src/core/` | The **Configurator core**: no QML and no OS calls. `PedalSession` connects, checks the protocol version, reads, edits and writes the configuration. `PedalLink` is the port it talks through. `KeyNames` names the Shortcut keys. |
| `../firmware/MacroPedal/src/core/Config.*`, `Base64.*` | The configuration document's codec and validator. They're compiled in from the firmware, so the Configurator encodes and validates exactly as the Controller does. |
| `src/app/` | The app: `UsbSerialLink` (the Pedal link over USB serial) and the QML UI. |
| `tests/` | Qt Test suites at the Configurator core's seam (see below). |

The protocol itself is described in
[`docs/configuration-protocol.md`](../docs/configuration-protocol.md).

## Prerequisites (Windows)

- Qt 6.8 or newer with Qt Quick, Qt Quick Controls and **Qt Serial Port**
  (in the Qt Maintenance Tool, Qt Serial Port is under *Additional Libraries*)
- The compiler that kit was built with, plus CMake and Ninja; the Qt installer
  puts all three under `C:\Qt\Tools`. Kits and compilers must match:

  | Kit | Compiler |
  | --- | --- |
  | `llvm-mingw_64` | the `llvm-mingw<version>_64` toolchain with the same LLVM version |
  | `mingw_64` | the `mingw<version>_64` toolchain with the same GCC version (Qt 6.12 uses GCC 15.1) |

The build takes Qt's location from `CMAKE_PREFIX_PATH`; nothing in the
project names a Qt version or path. Development used Qt 6.12.0
`llvm-mingw_64` with `llvm-mingw2217_64`. None of these need to be on `PATH`
globally. In Git Bash, for one shell (adjust the folders to your
installation):

```bash
export QT_KIT=/c/Qt/6.12.0/llvm-mingw_64
```

```bash
export PATH="/c/Qt/Tools/llvm-mingw2217_64/bin:/c/Qt/Tools/CMake_64/bin:/c/Qt/Tools/Ninja:$QT_KIT/bin:$PATH"
```

## Build

From the repository root:

```bash
cmake -S configurator -B configurator/build -G Ninja -DCMAKE_PREFIX_PATH="$QT_KIT"
```

```bash
cmake --build configurator/build
```

## Run the tests

```bash
ctest --test-dir configurator/build --output-on-failure
```

The suites:

- `tst_pedalsession` tests the core against a scripted fake Pedal link. It
  covers what the core sends, `#` diagnostic lines, protocol version checks,
  rejected and unsaved saves, and the link dropping mid-edit or mid-save.
- `tst_controllerparity` tests the core against the **real Controller core**
  (`firmware/MacroPedal/src/core/*.cpp`), through an in-memory link framed
  like USB serial. It writes Tap Shortcuts with every modifier combination,
  taps the virtual Pedal, and checks the HID reports. This proves the
  Configurator and the firmware agree on the protocol end to end.
- `tst_keynames` covers the Shortcut key names.

Each suite is also a standalone program; for example, run
`configurator/build/tst_pedalsession.exe` to see every test by name.

## Launch the app

```bash
configurator/build/MacroPedalConfigurator.exe
```

1. Plug the Controller in over USB.
2. Pick its serial port (use **Refresh** if it isn't listed yet) and click
   **Connect**. The Configurator remembers the port.
3. Pick a Profile, then choose the modifiers and key for its Tap.
4. Click **Save to Controller**, then tap the Pedal.

## How saving behaves

- A save writes the whole configuration document, but it first asks the
  Controller which Profile is active and keeps that one, so it never undoes a
  Profile Cycle.
- Edits the Controller would reject are refused as you make them, with the
  Controller's own reason (the same validation code runs on both sides).
- If the link drops, unsaved edits stay. After reconnecting they're kept
  only if the Controller still holds the configuration they were made to;
  otherwise they're discarded, and the app says so.
- The editor offers Ctrl, Shift, Alt and Win. A Shortcut read from the
  Controller with a right-hand modifier (such as Right Ctrl) shows it as the
  plain modifier and keeps it on the right while it stays ticked.
- There is no reply timeout yet. If a port never answers (the wrong COM
  port, say), click **Disconnect**. Ticket 11 adds the link and status
  handling for that.

Running the `.exe` outside that shell needs Qt's DLLs on `PATH`, or
`windeployqt` (the installer ticket will bundle them).
