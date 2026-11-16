# Download

Every MacroPedal file comes from the project's
[latest GitHub release](https://github.com/JebadiahParillo/MacroPedal/releases/latest).
This site doesn't host copies, so what you download is always the release
build, next to its checksums and release notes.

| File | What it's for |
| --- | --- |
| `MacroPedal-firmware-<version>.uf2` | The Controller's firmware. Double-tap the reset button and copy it onto the drive that appears. |
| `MacroPedal-Configurator-<version>-setup.exe` | The Configurator for Windows: edits Profiles and switches them per game. |
| `MacroPedal-hardware-<version>.zip` | The Holder in both styles (box with lid, round with end cap) and the thread test piece, as 3MF, STL and STEP. |
| `SHA256SUMS.txt` | Checksums for the files above. |

To check a download in PowerShell, compare the output of
`Get-FileHash <file>` with its line in `SHA256SUMS.txt`.

The installer isn't code-signed, so Windows SmartScreen may warn you the
first time. See [the SmartScreen warning](../README.md#the-smartscreen-warning).

Older versions are on the
[releases page](https://github.com/JebadiahParillo/MacroPedal/releases).
To build any of these files yourself, see
[Building from source](developing.md).
