# Helpers shared by the release scripts. Dot-source it:
#   . (Join-Path $PSScriptRoot 'release-lib.ps1')
# Windows PowerShell 5.1 compatible (no ?:, ??, or && in here). Hex literals
# above 0x7FFFFFFF are negative Int32s there, hence [Convert]::ToUInt32.

# The printed parts the hardware zip must hold, each as .stl and .step, as
# hardware\make_holder.py and make_thread_test_piece.py name them.
function Get-HardwareParts {
    @(
        'holder', 'holder-lid', 'holder-nut',
        'thread-test-piece',
        'thread-test-half-inch-npt', 'thread-test-m20x1.5',
        'thread-test-pg13.5', 'thread-test-pg11'
    )
}

# The release version: the firmware's kFirmwareVersion. The Configurator's
# CMake project VERSION must agree, so the installer, the exe and the .uf2
# all carry one number.
function Get-ReleaseVersion {
    param([Parameter(Mandatory)][string]$Root)
    $versionH = Get-Content -Raw (Join-Path $Root 'firmware\MacroPedal\src\core\Version.h')
    $m = [regex]::Match($versionH, 'kFirmwareVersion\s*=\s*"([^"]+)"')
    if (-not $m.Success) { throw 'No kFirmwareVersion in firmware\MacroPedal\src\core\Version.h.' }
    $firmware = $m.Groups[1].Value

    $cmake = Get-Content -Raw (Join-Path $Root 'configurator\CMakeLists.txt')
    $m = [regex]::Match($cmake, 'project\s*\(\s*MacroPedalConfigurator\s+VERSION\s+([0-9.]+)')
    if (-not $m.Success) { throw 'No project VERSION in configurator\CMakeLists.txt.' }
    $configurator = $m.Groups[1].Value

    if ($firmware -notmatch '^\d+\.\d+\.\d+$') {
        throw "Firmware version '$firmware' is not MAJOR.MINOR.PATCH."
    }
    if ($firmware -ne $configurator) {
        throw "Version mismatch: firmware $firmware, Configurator $configurator. Bump both together."
    }
    $firmware
}

# Refuses a build that is not MSVC Release: a MinGW build has no Qt
# Bluetooth backend on Windows, and a Debug build needs the debug runtime.
function Assert-MsvcReleaseBuild {
    param([Parameter(Mandatory)][string]$BuildDir)
    $cache = Join-Path $BuildDir 'CMakeCache.txt'
    if (-not (Test-Path $cache)) { throw "No CMakeCache.txt in $BuildDir; run release\build-configurator.cmd." }
    $text = Get-Content -Raw $cache
    if ($text -notmatch '(?m)^CMAKE_CXX_COMPILER_ID[^=]*=MSVC\s*$' -and
        $text -notmatch '(?mi)^CMAKE_CXX_COMPILER:[A-Z]+=.*[\\/]cl\.exe\s*$') {
        throw "$BuildDir is not an MSVC build. The release ships the MSVC build (Qt's Windows Bluetooth backend)."
    }
    if ($text -notmatch '(?m)^CMAKE_BUILD_TYPE:[A-Z]+=Release\s*$') {
        throw "$BuildDir is not a Release build."
    }
}

# The x64 MSVC C++ runtime DLL folder (Microsoft.VC*.CRT) to deploy app-local.
function Get-MsvcRuntimeDir {
    $candidates = @()
    if ($env:VCToolsRedistDir) {
        $candidates += Get-ChildItem (Join-Path $env:VCToolsRedistDir 'x64') -Directory -Filter 'Microsoft.VC*.CRT' -ErrorAction SilentlyContinue
    }
    if (-not $candidates) {
        $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
        if (Test-Path $vswhere) {
            $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
            if ($vs) {
                # Redist\MSVC\<version>\x64\Microsoft.VC*.CRT, newest version first.
                $candidates += Get-ChildItem (Join-Path $vs 'VC\Redist\MSVC') -Directory |
                    Where-Object { $_.Name -match '^\d+(\.\d+)+$' } |
                    Sort-Object { [version]$_.Name } -Descending |
                    ForEach-Object { Get-ChildItem (Join-Path $_.FullName 'x64') -Directory -Filter 'Microsoft.VC*.CRT' -ErrorAction SilentlyContinue }
            }
        }
    }
    $dir = $candidates | Select-Object -First 1
    if (-not $dir -or -not (Test-Path (Join-Path $dir.FullName 'vcruntime140.dll'))) {
        throw 'MSVC runtime (Microsoft.VC*.CRT) not found; install the MSVC x64 build tools.'
    }
    $dir.FullName
}

# Inno Setup 6's command-line compiler: on PATH, or a per-machine or per-user install.
function Find-Iscc {
    $onPath = Get-Command 'ISCC.exe' -ErrorAction SilentlyContinue
    if ($onPath) { return $onPath.Source }
    foreach ($dir in @(
            (Join-Path ${env:ProgramFiles(x86)} 'Inno Setup 6'),
            (Join-Path $env:ProgramFiles 'Inno Setup 6'),
            (Join-Path $env:LOCALAPPDATA 'Programs\Inno Setup 6'))) {
        $iscc = Join-Path $dir 'ISCC.exe'
        if (Test-Path $iscc) { return $iscc }
    }
    throw 'Inno Setup 6 not found. Install it from https://jrsoftware.org/isdl.php (or: winget install JRSoftware.InnoSetup).'
}

# The UF2 family ID of the nRF52840 (what the XIAO's bootloader accepts).
$script:Nrf52840Family = [Convert]::ToUInt32('ADA52840', 16)
# Below this address live the MBR and SoftDevice; an application image never
# writes there (S140 v6 apps start at 0x26000, v7 at 0x27000).
$script:Nrf52AppStart = [Convert]::ToUInt32('26000', 16)

# Checks that a file is a well-formed nRF52840 application UF2, so the
# release never ships a .hex, a bootloader image or a truncated file.
function Assert-Uf2 {
    param([Parameter(Mandatory)][string]$Path)
    if (-not (Test-Path $Path)) { throw "No UF2 at $Path." }
    $bytes = [IO.File]::ReadAllBytes((Resolve-Path $Path).Path)
    if ($bytes.Length -eq 0 -or $bytes.Length % 512 -ne 0) {
        throw "$Path is not a UF2: $($bytes.Length) bytes is not a whole number of 512-byte blocks."
    }
    $count = $bytes.Length / 512
    for ($i = 0; $i -lt $count; $i++) {
        $o = $i * 512
        $u = { param($at) [BitConverter]::ToUInt32($bytes, $o + $at) }
        if ((& $u 0) -ne [Convert]::ToUInt32('0A324655', 16) -or (& $u 4) -ne [Convert]::ToUInt32('9E5D5157', 16) -or
            (& $u 508) -ne [Convert]::ToUInt32('0AB16F30', 16)) {
            throw "$Path block $i has bad UF2 magic numbers."
        }
        $flags = & $u 8
        if (($flags -band 0x2000) -eq 0 -or (& $u 28) -ne $script:Nrf52840Family) {
            throw "$Path block $i is not for the nRF52840 (family 0xADA52840)."
        }
        if ((& $u 20) -ne $i -or (& $u 24) -ne $count) {
            throw "$Path block $i is numbered $(& $u 20) of $(& $u 24); expected $i of $count."
        }
        if ((& $u 12) -lt $script:Nrf52AppStart) {
            throw ("$Path block $i writes to 0x{0:X}, below the application area." -f (& $u 12))
        }
    }
}
