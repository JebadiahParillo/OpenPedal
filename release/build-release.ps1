<#
.SYNOPSIS
Packages a MacroPedal release into one folder of upload-ready assets.

.DESCRIPTION
Takes what the earlier steps built and writes, into -OutDir:

  MacroPedal-Configurator-<v>-setup.exe  Inno Setup installer (MSVC build,
                                         windeployqt'd, MSVC runtime app-local)
  MacroPedal-firmware-<v>.uf2            firmware for UF2 drag-and-drop
  MacroPedal-hardware-<v>.zip            Holder and thread test piece STL/STEP,
                                         with the CERN-OHL-P licence
  SHA256SUMS.txt                         checksums of the above

Inputs it does not build itself:
  - the Configurator's MSVC Release build (release\build-configurator.cmd);
  - the firmware .uf2 (arduino-cli, see .github\workflows\release.yml);
  - hardware\out (freecadcmd hardware\make_holder.py and
    make_thread_test_piece.py).

The release version is the firmware's kFirmwareVersion, which must equal the
Configurator's CMake project VERSION (and the tag, when -Tag is given).

.PARAMETER SkipFirmware
Dry run without a .uf2 (none can be built on a machine without the nRF52
Arduino core). The installer and hardware zip are still made.
#>
[CmdletBinding()]
param(
    [string]$BuildDir,      # default configurator\build-msvc
    [string]$QtDir = 'C:\Qt\6.12.0\msvc2022_64',
    [string]$Uf2,
    [switch]$SkipFirmware,
    [string]$HardwareOut,   # default hardware\out
    [string]$OutDir,        # default dist
    [string]$Iscc,
    [string]$Tag
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
. (Join-Path $PSScriptRoot 'release-lib.ps1')

$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
# (Windows PowerShell 5.1 has no $PSScriptRoot in param defaults.)
if (-not $BuildDir) { $BuildDir = Join-Path $root 'configurator\build-msvc' }
if (-not $HardwareOut) { $HardwareOut = Join-Path $root 'hardware\out' }
if (-not $OutDir) { $OutDir = Join-Path $root 'dist' }
$version = Get-ReleaseVersion -Root $root
if ($Tag -and $Tag -ne "v$version") {
    throw "Tag '$Tag' does not match the source version v$version."
}
Write-Host "MacroPedal $version"

# --- Fresh output and staging folders ----------------------------------------
if (Test-Path $OutDir) { Remove-Item -Recurse -Force $OutDir }
New-Item -ItemType Directory -Force $OutDir | Out-Null
$OutDir = (Resolve-Path $OutDir).Path
$stage = Join-Path $OutDir 'stage'
$appStage = Join-Path $stage 'configurator'
New-Item -ItemType Directory -Force $appStage | Out-Null

# --- Configurator: the MSVC build, Qt, the MSVC runtime, licences -------------
Assert-MsvcReleaseBuild -BuildDir $BuildDir
# qt_standard_project_setup() puts executables at the top of the build tree.
$exe = Join-Path $BuildDir 'MacroPedalConfigurator.exe'
if (-not (Test-Path $exe)) { throw "No Configurator exe at $exe; run release\build-configurator.cmd." }
Copy-Item $exe $appStage

$windeployqt = Join-Path $QtDir 'bin\windeployqt.exe'
& $windeployqt --release --qmldir (Join-Path $root 'configurator\src\app') `
    --no-compiler-runtime --no-translations --no-opengl-sw `
    (Join-Path $appStage 'MacroPedalConfigurator.exe')
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed ($LASTEXITCODE)." }
foreach ($required in 'Qt6Bluetooth.dll', 'Qt6SerialPort.dll', 'Qt6Quick.dll',
                      'platforms\qwindows.dll') {
    if (-not (Test-Path (Join-Path $appStage $required))) {
        throw "windeployqt did not deploy $required."
    }
}

# App-local MSVC runtime: no separate vc_redist install, and it leaves with
# the uninstaller.
$crt = Get-MsvcRuntimeDir
Write-Host "MSVC runtime from $crt"
Copy-Item (Join-Path $crt '*.dll') $appStage

$licences = Join-Path $appStage 'licenses'
New-Item -ItemType Directory -Force $licences | Out-Null
Copy-Item (Join-Path $root 'LICENSE') (Join-Path $licences 'LICENSE.txt')
Copy-Item (Join-Path $PSScriptRoot 'THIRD-PARTY-NOTICES.txt') $licences
Copy-Item (Join-Path $PSScriptRoot 'licenses\*.txt') $licences

# --- Installer ---------------------------------------------------------------
if (-not $Iscc) { $Iscc = Find-Iscc }
& $Iscc /Q "/DAppVersion=$version" "/DSourceDir=$appStage" "/DOutputDir=$OutDir" `
    (Join-Path $PSScriptRoot 'MacroPedal.iss')
if ($LASTEXITCODE -ne 0) { throw "Inno Setup failed ($LASTEXITCODE)." }
$setup = Join-Path $OutDir "MacroPedal-Configurator-$version-setup.exe"
if (-not (Test-Path $setup)) { throw "Inno Setup wrote no $setup." }

# --- Firmware ----------------------------------------------------------------
if ($Uf2) {
    Assert-Uf2 -Path $Uf2
    Copy-Item $Uf2 (Join-Path $OutDir "MacroPedal-firmware-$version.uf2")
} elseif (-not $SkipFirmware) {
    throw 'No -Uf2 given. Pass the built firmware, or -SkipFirmware for a dry run.'
} else {
    Write-Warning 'No firmware .uf2: this is NOT a complete release.'
}

# --- Hardware ----------------------------------------------------------------
$hwStage = Join-Path $stage "MacroPedal-hardware-$version"
New-Item -ItemType Directory -Force $hwStage | Out-Null
foreach ($part in Get-HardwareParts) {
    foreach ($ext in 'stl', 'step') {
        $file = Join-Path $HardwareOut "$part.$ext"
        if (-not (Test-Path $file)) {
            throw "Missing $file; run freecadcmd hardware\make_holder.py and make_thread_test_piece.py."
        }
        Copy-Item $file $hwStage
    }
}
Copy-Item (Join-Path $root 'hardware\LICENSE') (Join-Path $hwStage 'LICENSE.txt')
Copy-Item (Join-Path $root 'hardware\README.md') $hwStage
Compress-Archive -Path (Join-Path $hwStage '*') `
    -DestinationPath (Join-Path $OutDir "MacroPedal-hardware-$version.zip")

# --- Checksums ---------------------------------------------------------------
Remove-Item -Recurse -Force $stage
$assets = Get-ChildItem $OutDir -File | Sort-Object Name
$sums = $assets | ForEach-Object {
    '{0}  {1}' -f (Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLower(), $_.Name
}
[IO.File]::WriteAllLines((Join-Path $OutDir 'SHA256SUMS.txt'), [string[]]$sums)

Write-Host "Release assets in ${OutDir}:"
Get-ChildItem $OutDir -File | ForEach-Object { Write-Host ('  {0,-45} {1,12:N0} bytes' -f $_.Name, $_.Length) }
