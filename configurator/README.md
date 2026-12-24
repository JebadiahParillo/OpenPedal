# Configurator

The Qt 6 (C++ and QML) desktop app that edits the Profiles stored on the
Controller. It connects over Bluetooth (or USB as the fallback), shows the
Pedal's status (connection, battery, Active Profile and firmware version),
and edits the Profiles: create, rename, duplicate, delete and reorder them,
set each one's Game Match (picked from the installed Steam games, or browsed
for), Competitive flag, Pause variation and Multi-press Window, and bind an
Action to each Gesture (Tap, Long Press, Double Press, Triple Press): a
Shortcut (any of Ctrl, Shift, Alt and Win plus one key), a Sequence of
Shortcuts, typed text and Pauses, a Hold, or a Media Key. It refuses any edit
the Controller would reject, with the Controller's own reason. It lives in
the system tray and switches the Active Profile to match the game in front.

## Layout

| Path | What it is |
| --- | --- |
| `src/core/` | The **Configurator core**: no QML and no OS calls. `PedalSession` connects, checks the protocol version, reads, edits and writes the configuration, follows the status (battery, Active Profile) and gives up on a link that doesn't open or answer in time, on a `SessionTimer`. `PedalLink` is the port it talks through. `ChunkedPedalLink` is the BLE message framing (length-prefixed messages in MTU-sized chunks) for a GATT adapter to build on, and `SwitchablePedalLink` passes through to whichever link (Bluetooth or USB) is chosen. `ActionMaps` turns Actions into the maps the QML editor edits and back, and describes them in words; `ProfileEdits` adds, removes and reorders Profiles, keeping the Active and Default Profiles on theirs. `KeyNames` names the Shortcut keys and Media Keys. `SteamLibrary` scans the Steam libraries for installed games and their executables, through the Filesystem root port, `FileSystem`. `GameMatch` resolves the foreground program to a Profile (or the Default Profile), and `ProfileSwitcher` is the switching policy, fed by the Foreground program port, `ForegroundProgram`. `AutoConnect` keeps the Pedal connected from the tray, and `LowBatteryAlert` decides when to warn of a low battery. |
| `../firmware/OpenPedal/src/core/Config.*`, `Base64.*`, `ChunkFramer.*`, `UsLayout.*` | The configuration document's codec and validator, the BLE chunk framing, and the US layout text steps are typed with. They're compiled in from the firmware, so the Configurator encodes, validates and frames exactly as the Controller does. |
| `src/app/` | The app: `BluetoothLink` (the Pedal link over Bluetooth LE, on Qt Bluetooth), `UsbSerialLink` (the Pedal link over USB serial), `PedalConnection` (which of the two is used), `LocalFileSystem` (the Filesystem root over the real disk), `GameLibrary` (runs the Steam scan off the UI thread), `Win32ForegroundProgram` (the Foreground program port: the foreground window's executable name), `TrayIcon` (the tray icon, tooltip, menu and notifications), `StartWithWindows` (the per-user Run entry) and the QML UI. |
| `tests/` | Qt Test suites at the Configurator core's seam (see below). |

The protocol itself is described in
[`docs/configuration-protocol.md`](../docs/configuration-protocol.md).

## Prerequisites (Windows)

- Qt 6.8 or newer with Qt Quick, Qt Quick Controls, **Qt Serial Port** and
  **Qt Bluetooth** (in the Qt Maintenance Tool, both are under *Additional
  Libraries*)
- **For Bluetooth, an MSVC kit.** Qt's Windows Bluetooth backend (WinRT)
  is only in the MSVC builds of Qt. The MinGW and llvm-mingw builds of Qt
  Bluetooth are stubs that find no devices: the Configurator still builds
  and runs with them, but offers USB only and says why. Building with an
  MSVC kit needs Visual Studio or its Build Tools (the C++ workload).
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

- `tst_pedalsession` tests the core against a scripted fake Pedal link and
  a hand-run timer. It covers what the core sends, `#` diagnostic lines,
  protocol version checks and the incompatibility warning, the status
  (battery, firmware, Active Profile), rejected and unsaved saves, the link
  dropping mid-edit or mid-save, and giving up on a link that never opens
  or a Controller that stops answering.
- `tst_chunkedlink` tests the BLE message framing against a fake GATT
  channel: chunking at the MTU, one write in flight at a time, reassembly
  across chunk boundaries, and dropping half a message when the link drops.
- `tst_bleparity` tests the core against the real Controller core over
  that framing at both ends (the Controller's own `ChunkFramer`), at MTU 23
  and 247, with a configuration hundreds of chunks long, and with the link
  cut part-way through a command or a reply.
- `tst_switchablelink` covers choosing Bluetooth or USB.
- `tst_controllerparity` tests the core against the **real Controller core**
  (`firmware/OpenPedal/src/core/*.cpp`), through an in-memory link framed
  like USB serial. It writes Tap Shortcuts with every modifier combination,
  taps the virtual Pedal, and checks the HID reports. This proves the
  Configurator and the firmware agree on the protocol end to end.
- `tst_profileeditor` tests the Profile and Action editor against the real
  Controller core: every Action type on every Gesture is saved, read back
  and played (typed Sequences, Holds, Media Keys), Profiles are added,
  duplicated, deleted and reordered, and each edit the Configurator refuses
  (limits, Competitive rules, the Hold-only rule) is one the Controller
  rejects with the same reason.
- `tst_actioneditor` loads the app's `ActionEditor.qml` on a session with the
  real Controller core, and checks that a Sequence's steps show their keys
  and keep them when a modifier changes.
- `tst_profileswitcher` tests automatic switching against a scripted
  Foreground program and the fake Pedal link: Game Match resolution
  (letter case, first match, the Default Profile fallback), the debounce,
  no redundant `SET ACTIVE` (already active, already being activated, a
  Profile Cycle left alone), the link being down or a save running, and
  the Controller refusing a switch.
- `tst_tray` covers staying connected (at launch, retrying a dropped link,
  not retrying a disconnect by hand or an incompatible Controller) and
  when the low-battery warning is given.
- `tst_windowsadapters` runs the foreground watcher's process lookup on the
  real system, and Start with Windows against a throwaway registry key.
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
configurator/build/OpenPedalConfigurator.exe
```

1. Over Bluetooth: pair the Pedal in Windows' Bluetooth settings first (it
   is a Bluetooth keyboard, named OpenPedal), and press it to wake it.
   Choose **Bluetooth** and click **Connect**. The first connection searches
   for the Pedal for up to 10 seconds; later ones go straight to it.

   Over USB: plug the Controller in, choose **USB**, pick its serial port
   (use **Refresh** if it isn't listed yet) and click **Connect**.

   The Configurator remembers the choice and the port.
2. The status panel shows the connection, the battery level (refreshed
   every 5 minutes), the Active Profile and the firmware version. A Controller
   that speaks another protocol version is not read; the panel says which
   one to update.
3. Pick a Profile, or add one with **+** (**⧉** duplicates, **▲**/**▼**
   reorder, the bin deletes). Give it a name and choose what each Gesture
   does: a **Shortcut**, a **Sequence** (add Shortcut, text and Pause
   steps), a **Hold** (pressed for as long as your foot is down; it must be
   the Profile's only Gesture) or a **Media Key**. Mark a Profile **Competitive**
   when its game bans one press doing several things (CS2, FACEIT titles,
   Blizzard titles): such a Profile can't hold Sequences.
   Text is typed as on a US keyboard layout.
4. To tie the Profile to a game, click **Choose game…** and pick it from the
   installed Steam games (check **Runs as** if the game has several
   executables), or click **Browse for .exe…** for any other game.
5. Click **Save to Controller**, then tap the Pedal.

## The tray and automatic switching

- Closing the window leaves the Configurator in the tray, still switching.
  Click the tray icon to reopen the window; right-click it for **Start with
  Windows** and **Quit**. The icon is green while connected; its tooltip shows
  the Active Profile and the battery.
- Once a connection has worked, the Configurator connects again at its next
  launch, and every minute after the link drops (a Pedal on battery Sleeps
  and wakes on a press). **Disconnect** stops that until the next
  **Connect**.
- Whenever the program in front changes and stays for half a second, the
  Configurator activates the first Profile whose Game Match is that
  program's executable name (ignoring letter case), or the Default Profile
  if none is. It never sends `SET ACTIVE` for the Profile already active,
  and it leaves a Profile Cycle alone until focus moves. While disconnected
  or saving it waits, then catches up. Game Matches count once they are
  saved to the Controller.
- **Start with Windows** adds `OpenPedal Configurator` to
  `HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Run`
  (per user, no administrator rights), which starts it with `--tray`: no
  window, straight to the tray.
- Below 20 % the tray warns once that the battery is low; it warns again
  only after the battery has been charged past 30 %.
- Starting the Configurator while it is running opens the running one's
  window instead.
- To find the program in front, it reads the foreground window's process ID
  and looks its name up in a process snapshot (Toolhelp). It never opens a
  handle to the game's process, installs no hook or driver, and never
  sends input (see `docs/adr/0001`).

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

## Connection handling

- The app never waits on the Pedal. A link that hasn't opened within 30
  seconds (a sleeping or distant Pedal, say), or a Controller that hasn't
  answered a command within 5 seconds, is closed with a message saying
  so. Over Bluetooth the 5 seconds start again whenever a chunk of a long
  command is acknowledged or a chunk of its reply arrives, so a large save
  or read at the default MTU never times out while it is still moving.
- On battery the Controller can Sleep in the middle of a session (the Idle
  Timeout counts Pedal presses, not configuration). The link drops, the
  app shows it as disconnected and keeps any unsaved edits; press the Pedal
  and click **Connect** again.
- Over Bluetooth, each command chunk is written with response, so the
  Controller's buffer can't overrun.

Running the `.exe` outside that shell needs Qt's DLLs on `PATH`, or
`windeployqt`. The installer bundles them; see
[`release/README.md`](../release/README.md).
