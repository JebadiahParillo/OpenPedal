# Release pipeline

A release is four files: the Configurator installer, the firmware `.uf2`, a
zip of the Holder 3MF/STL/STEP files, and `SHA256SUMS.txt`.
`.github/workflows/release.yml` builds and tests all of them on
`windows-latest`. Pushing a `vX.Y.Z` tag also creates a **draft** GitHub
release, which you then publish by hand.

## Versioning

There is one version number for the whole release. It's set in two places,
which must agree, and the tag must match them:

- `kFirmwareVersion` in `firmware/MacroPedal/src/core/Version.h`;
- `project(... VERSION ...)` in `configurator/CMakeLists.txt`.

`build-release.ps1` refuses to package if they differ. To release, bump both,
commit, then push the tag `vX.Y.Z`.

## Building locally (dry run)

You need:

- Visual Studio or Build Tools with the C++ x64 tools;
- Qt 6.12 `msvc2022_64`, with Serial Port and Connectivity;
- [Inno Setup 6](https://jrsoftware.org/isdl.php);
- FreeCAD 1.1 (for the hardware files).

Run these from the repository root:

```bat
release\build-configurator.cmd
"C:\Program Files\FreeCAD 1.1\bin\freecadcmd.exe" hardware\make_holder.py
"C:\Program Files\FreeCAD 1.1\bin\freecadcmd.exe" hardware\make_holder.py -- --style round
"C:\Program Files\FreeCAD 1.1\bin\freecadcmd.exe" hardware\make_thread_test_piece.py
powershell -ExecutionPolicy Bypass -File release\build-release.ps1 -SkipFirmware
powershell -ExecutionPolicy Bypass -File release\test-installer.ps1 -Setup dist\MacroPedal-Configurator-<version>-setup.exe
```

The assets land in `dist\`. On a machine with the Seeed nRF52 Arduino core,
pass `-Uf2 <path>` instead of `-SkipFirmware`. The workflow's `firmware` job
shows how to build the file with `arduino-cli` and `uf2conv.py`.

Run `release\tests\test-release-lib.ps1` to test the packaging checks: UF2
validation, version agreement, and that the build is MSVC Release.

## What the scripts do

- **`build-configurator.cmd`** builds the Configurator as MSVC Release and runs
  its tests. The release must use the MSVC build, because only that build has
  Qt's Windows Bluetooth backend.
- **`build-release.ps1`** stages the exe and runs `windeployqt --release
  --qmldir configurator\src\app`. It adds the MSVC runtime DLLs next to the
  exe, plus the licences, and compiles `MacroPedal.iss`. It also checks the
  `.uf2`, zips `hardware\out` with the CERN-OHL-P licence, and writes the
  checksums.
- **`MacroPedal.iss`** is the unsigned Inno Setup installer. It installs per
  user without a UAC prompt. It has an optional Start with Windows task, which
  writes the same HKCU Run entry as the Configurator's own setting. Uninstalling stops
  the Configurator, then removes its files, the Run entry and its settings.
- **`test-installer.ps1`** installs silently into a temporary folder, checks
  the files, version, shortcut and Run entry, and launches the Configurator. It then
  uninstalls with the Configurator still running and checks that nothing is left
  behind. It refuses to run if the Configurator is installed or running.
