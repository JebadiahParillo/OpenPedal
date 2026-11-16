# Tests for release\release-lib.ps1: which UF2 files the release accepts,
# and how the release version is read. No Pester needed:
#   powershell -NoProfile -ExecutionPolicy Bypass -File release\tests\test-release-lib.ps1
# Exits non-zero if any test fails.

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
. (Join-Path $PSScriptRoot '..\release-lib.ps1')

$script:failures = 0
function Test-Case([string]$Name, [scriptblock]$Body) {
    try { & $Body; Write-Host "PASS  $Name" }
    catch { $script:failures++; Write-Host "FAIL  $Name`n      $($_.Exception.Message)" }
}
function Assert-Throws([scriptblock]$Body, [string]$Like) {
    try { & $Body | Out-Null } catch {
        if ($_.Exception.Message -notlike "*$Like*") {
            throw "Threw '$($_.Exception.Message)', expected *$Like*"
        }
        return
    }
    throw "Did not throw (expected *$Like*)."
}
function Assert-Equal($Expected, $Actual) {
    if ($Expected -ne $Actual) { throw "Expected '$Expected', got '$Actual'." }
}

$tmp = Join-Path ([IO.Path]::GetTempPath()) ("macropedal-release-test-" + [guid]::NewGuid())
New-Item -ItemType Directory $tmp | Out-Null

# A UF2 of $Blocks blocks, as uf2conv.py writes for the nRF52840, with one
# field optionally overridden: @{ Block = 0; Offset = 28; Value = 0x1234 }.
function New-Uf2([int]$Blocks = 3, [uint32]$Address = 0x27000, $Override = $null) {
    $bytes = New-Object byte[] (512 * $Blocks)
    for ($i = 0; $i -lt $Blocks; $i++) {
        $fields = @{  # a Hashtable: [ordered] would index ints by position
            0   = [Convert]::ToUInt32('0A324655', 16)
            4   = [Convert]::ToUInt32('9E5D5157', 16)
            8   = [uint32]0x2000                    # familyID present
            12  = [uint32]($Address + 256 * $i)
            16  = [uint32]256
            20  = [uint32]$i
            24  = [uint32]$Blocks
            28  = [Convert]::ToUInt32('ADA52840', 16)
            508 = [Convert]::ToUInt32('0AB16F30', 16)
        }
        if ($Override -and $Override.Block -eq $i) { $fields[[int]$Override.Offset] = [uint32]$Override.Value }
        foreach ($at in $fields.Keys) {
            [BitConverter]::GetBytes([uint32]$fields[$at]).CopyTo($bytes, 512 * $i + $at)
        }
    }
    $path = Join-Path $tmp ([guid]::NewGuid().ToString() + '.uf2')
    [IO.File]::WriteAllBytes($path, $bytes)
    $path
}

try {
    Test-Case 'accepts an nRF52840 application UF2' {
        Assert-Uf2 -Path (New-Uf2)
    }
    Test-Case 'rejects a file that is not whole 512-byte blocks (a .hex, say)' {
        $hex = Join-Path $tmp 'firmware.hex'
        Set-Content $hex ':10000000...' -Encoding ascii
        Assert-Throws { Assert-Uf2 -Path $hex } 'not a UF2'
    }
    Test-Case 'rejects an empty file' {
        $empty = Join-Path $tmp 'empty.uf2'
        [IO.File]::WriteAllBytes($empty, (New-Object byte[] 0))
        Assert-Throws { Assert-Uf2 -Path $empty } 'not a UF2'
    }
    Test-Case 'rejects a missing file' {
        Assert-Throws { Assert-Uf2 -Path (Join-Path $tmp 'nope.uf2') } 'No UF2'
    }
    Test-Case 'rejects bad magic in a later block' {
        Assert-Throws { Assert-Uf2 -Path (New-Uf2 -Override @{ Block = 2; Offset = 508; Value = 0 }) } 'magic'
    }
    Test-Case 'rejects another chip family (an RP2040 UF2)' {
        Assert-Throws { Assert-Uf2 -Path (New-Uf2 -Override @{ Block = 0; Offset = 28; Value = [Convert]::ToUInt32('E48BFF56', 16) }) } 'nRF52840'
    }
    Test-Case 'rejects a UF2 without a family ID' {
        Assert-Throws { Assert-Uf2 -Path (New-Uf2 -Override @{ Block = 1; Offset = 8; Value = 0 }) } 'nRF52840'
    }
    Test-Case 'rejects a truncated UF2 (block count disagrees)' {
        Assert-Throws { Assert-Uf2 -Path (New-Uf2 -Override @{ Block = 1; Offset = 24; Value = 5 }) } 'expected 1 of 3'
    }
    Test-Case 'rejects an image that writes over the SoftDevice' {
        Assert-Throws { Assert-Uf2 -Path (New-Uf2 -Address 0x26000) } 'below the application area'
    }

    # A hardware\out holding the given part files (names with extensions).
    function New-HardwareOut([string[]]$Files) {
        $dir = Join-Path $tmp ([guid]::NewGuid())
        New-Item -ItemType Directory $dir | Out-Null
        foreach ($f in $Files) { Set-Content (Join-Path $dir $f) 'x' }
        $dir
    }
    function All-Formats([string[]]$Parts) {
        foreach ($p in $Parts) { "$p.3mf"; "$p.stl"; "$p.step" }
    }
    $required = 'holder', 'holder-lid', 'holder-round', 'holder-round-cap', 'thread-test-piece'
    Test-Case 'hardware bundle takes every part in all three formats, new thread sizes included' {
        $out = New-HardwareOut ((All-Formats ($required + 'thread-test-m20x1.5' + 'thread-test-pg7')) + 'notes.txt')
        $names = @(Get-HardwareFiles -OutDir $out | ForEach-Object { Split-Path -Leaf $_ })
        Assert-Equal 21 $names.Count
        if ($names -notcontains 'thread-test-pg7.3mf') { throw 'thread-test-pg7.3mf left out' }
        if ($names -contains 'notes.txt') { throw 'notes.txt let in' }
    }
    Test-Case 'hardware bundle refuses a part missing one format' {
        $out = New-HardwareOut ((All-Formats $required) + 'thread-test-pg11.stl' + 'thread-test-pg11.step')
        Assert-Throws { Get-HardwareFiles -OutDir $out } 'thread-test-pg11.3mf'
    }
    Test-Case 'hardware bundle refuses an output folder without the Holder' {
        $out = New-HardwareOut (All-Formats 'thread-test-piece')
        Assert-Throws { Get-HardwareFiles -OutDir $out } 'No holder in'
    }

    # A fixture tree holding just the two files that carry the version.
    function New-VersionTree([string]$Firmware, [string]$Configurator) {
        $root = Join-Path $tmp ([guid]::NewGuid())
        New-Item -ItemType Directory (Join-Path $root 'firmware\MacroPedal\src\core') | Out-Null
        New-Item -ItemType Directory (Join-Path $root 'configurator') | Out-Null
        Set-Content (Join-Path $root 'firmware\MacroPedal\src\core\Version.h') `
            "const char* const kFirmwareVersion = `"$Firmware`";"
        Set-Content (Join-Path $root 'configurator\CMakeLists.txt') `
            "project(MacroPedalConfigurator VERSION $Configurator LANGUAGES CXX)"
        $root
    }
    Test-Case 'release version is the firmware and Configurator version when they agree' {
        Assert-Equal '1.4.2' (Get-ReleaseVersion -Root (New-VersionTree '1.4.2' '1.4.2'))
    }
    Test-Case 'refuses a release when firmware and Configurator versions differ' {
        Assert-Throws { Get-ReleaseVersion -Root (New-VersionTree '1.4.2' '1.4.1') } 'mismatch'
    }
    Test-Case 'refuses a version that is not MAJOR.MINOR.PATCH' {
        Assert-Throws { Get-ReleaseVersion -Root (New-VersionTree '1.4' '1.4') } 'MAJOR.MINOR.PATCH'
    }
    Test-Case 'this repository''s firmware and Configurator versions agree' {
        Get-ReleaseVersion -Root (Join-Path $PSScriptRoot '..\..') | Out-Null
    }

    function New-Cache([string]$Text) {
        $dir = Join-Path $tmp ([guid]::NewGuid())
        New-Item -ItemType Directory $dir | Out-Null
        Set-Content (Join-Path $dir 'CMakeCache.txt') $Text
        $dir
    }
    Test-Case 'accepts an MSVC Release build' {
        Assert-MsvcReleaseBuild -BuildDir (New-Cache "CMAKE_BUILD_TYPE:STRING=Release`nCMAKE_CXX_COMPILER:FILEPATH=C:/VS/bin/Hostx64/x64/cl.exe")
    }
    Test-Case 'refuses a MinGW build (no Windows Bluetooth backend)' {
        Assert-Throws { Assert-MsvcReleaseBuild -BuildDir (New-Cache "CMAKE_BUILD_TYPE:STRING=Release`nCMAKE_CXX_COMPILER:FILEPATH=C:/Qt/Tools/mingw1310_64/bin/g++.exe") } 'not an MSVC build'
    }
    Test-Case 'refuses an MSVC Debug build' {
        Assert-Throws { Assert-MsvcReleaseBuild -BuildDir (New-Cache "CMAKE_BUILD_TYPE:STRING=Debug`nCMAKE_CXX_COMPILER:FILEPATH=C:/VS/cl.exe") } 'not a Release build'
    }
} finally {
    Remove-Item -Recurse -Force $tmp
}

if ($script:failures) { Write-Host "$script:failures test(s) failed"; exit 1 }
Write-Host 'All release-lib tests passed'
