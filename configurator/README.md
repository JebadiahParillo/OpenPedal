# Configurator

The Qt 6 (C++ and QML) desktop app that edits the Profiles stored on the
Controller. It connects over USB, lists the Profiles, and edits each
Profile's Tap Shortcut (any of Ctrl, Shift, Alt and Win plus one key) and
Game Match (picked from the installed Steam games, or browsed for).
Bluetooth, the full Profile editor, the tray icon and automatic switching
come in later tickets.

## Layout

| Path | What it is |
| --- | --- |
| `src/core/` | The **Configurator core**: no QML and no OS calls. `PedalSession` connects, checks the protocol version, reads, edits and writes the configuration. `PedalLink` is the port it talks through. `KeyNames` names the Shortcut keys. `SteamLibrary` scans the Steam libraries for installed games and their executables, through the Filesystem root port, `FileSystem`. |
| `../firmware/MacroPedal/src/core/Config.*`, `Base64.*` | The configuration document's codec and validator. They're compiled in from the firmware, so the Configurator encodes and validates exactly as the Controller does. |
| `src/app/` | The app: `UsbSerialLink` (the Pedal link over USB serial), `LocalFileSystem` (the Filesystem root over the real disk), `GameLibrary` (runs the Steam scan off the UI thread) and the QML UI. |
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
- `tst_steamlibrary` tests the Steam library scan against fixture Steam
  directory trees held in memory: several library folders (in both
  `libraryfolders.vdf` formats), missing, malformed and odd manifests,
  missing library drives, and which executable is offered first for real
  game layouts (Unreal, Unity, Source, anti-cheat bootstraps, installers).
- `tst_localfilesystem` runs the same scan through the app's real-disk
  adapter, over a fixture tree written to a temporary folder.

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
4. To tie the Profile to a game, click **Choose game…** and pick it from the
   installed Steam games (check **Runs as** if the game has several
   executables), or click **Browse for .exe…** for any other game.
5. Click **Save to Controller**, then tap the Pedal.

## How the game picker finds executables

A Game Match is the name of the program that runs while the game is played
(the foreground executable, for example `cs2.exe`). Steam doesn't record it
anywhere simple:

- `steamapps/libraryfolders.vdf` (in the Steam folder, which Steam records
  in the registry under `HKCU\Software\Valve\Steam\SteamPath`) lists the
  library folders. Both its current format and the pre-2021 one are read.
- Each library's `steamapps/appmanifest_<appid>.acf` gives an installed
  game's name and install folder (`steamapps/common/<installdir>`), but no
  executable.
- Steam's binary `appcache/appinfo.vdf` does list launch executables, but
  it's an undocumented, versioned cache, and what it launches is often not
  what runs: Unreal Engine games launch a small bootstrap that starts
  `<Project>-Win64-Shipping.exe`, and anti-cheat games launch a protector
  that starts the real game.

So the scan searches each install folder, up to four folders deep, for
`.exe` files, and offers all of them, best guess first:

1. Programs that are never the game are left out: installers,
   uninstallers, redistributables, crash reporters, anti-cheat bootstraps
   and embedded browsers, and folders such as `_CommonRedist`, `Redist`,
   `__Installer`, `EasyAntiCheat`, `BattlEye` and Unreal's `Engine`.
2. Launchers, consoles, editors, config tools, uploaders and servers are
   offered after the rest.

   Neither rule uses a word that is part of the game's own name, so a game
   called "Crash …" keeps its executable.
3. Next come executables named like the game: its name, install folder or
   their initials (`hl2.exe` for Half-Life 2, `cs2.exe` for
   Counter-Strike 2), ignoring Unreal's `-Win64-Shipping` suffix.
4. Then the biggest first: the game itself is usually the biggest program
   it ships.

A game with no executable left (Steamworks Common Redistributables, say) is
not listed. When the best guess is wrong, the picker's **Runs as** list
offers the others, and **Browse for .exe…** takes any program. Manifests
or library folders that can't be read are skipped and listed under the
picker, so one broken file never hides the other games.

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
