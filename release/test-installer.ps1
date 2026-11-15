<#
.SYNOPSIS
Smoke-tests the Configurator installer: silent install, launch, uninstall.

.DESCRIPTION
  1. Installs the setup .exe silently (per user, into a temporary folder, with
     Start with Windows ticked).
  2. Checks the files (exe, Qt Bluetooth, the MSVC runtime, licences), the
     exe's version, the Start menu shortcut and the Start with Windows entry.
  3. Starts the installed Configurator with --tray and checks it is still
     running after a few seconds: a missing DLL, plugin or QML module kills it.
  4. Uninstalls silently, with the Configurator still running, and checks the
     folder, shortcut, Run entry, uninstall entry and settings are all gone.

It refuses to run while a Configurator is running or installed, so it never
touches a real install. Your HKCU\Software\MacroPedal settings are backed up
and restored, since the uninstaller removes them.

The launched Configurator runs for real: if your Controller is paired and
awake, it may connect and switch the Active Profile to match the foreground
program. Turn the Pedal off first if that matters.

Not covered: the interactive wizard, upgrades over an older version, and a
machine with no Visual C++ runtime or Qt at all. Do those by hand on a clean
Windows install (see the checklist in the release issue).
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Setup,
    [int]$LaunchSeconds = 8
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
. (Join-Path $PSScriptRoot 'release-lib.ps1')

$appId = '{6C1B7E52-3F0A-4D8E-9B1C-5A2E7F4D9C31}'  # MacroPedal.iss AppId
$exeName = 'MacroPedalConfigurator.exe'
$uninstallKey = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\${appId}_is1"
$runKey = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'
$runValue = 'MacroPedal Configurator'
$settingsKey = 'HKCU\Software\MacroPedal'
$shortcut = Join-Path ([Environment]::GetFolderPath('Programs')) 'MacroPedal Configurator.lnk'
$version = Get-ReleaseVersion -Root (Join-Path $PSScriptRoot '..')

function Get-RunValue {
    $item = Get-ItemProperty $runKey -Name $runValue -ErrorAction SilentlyContinue
    if ($item) { $item.$runValue } else { $null }
}
function Wait-Until([scriptblock]$Condition, [int]$Seconds, [string]$What) {
    $deadline = (Get-Date).AddSeconds($Seconds)
    while (-not (& $Condition)) {
        if ((Get-Date) -gt $deadline) { throw "Timed out waiting for $What." }
        Start-Sleep -Milliseconds 250
    }
}
# Starts the exe with --tray so that a missing DLL or a crash ends the process
# instead of leaving it alive behind a "DLL not found" or crash dialog: the
# child inherits SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX.
function Start-Configurator([string]$Exe) {
    if (-not ('MacroPedalTest.ErrorMode' -as [type])) {
        Add-Type -Namespace MacroPedalTest -Name ErrorMode -MemberDefinition `
            '[DllImport("kernel32.dll")] public static extern uint SetErrorMode(uint mode);'
    }
    $previous = [MacroPedalTest.ErrorMode]::SetErrorMode(3)
    try {
        $info = New-Object Diagnostics.ProcessStartInfo $Exe, '--tray'
        $info.UseShellExecute = $false  # CreateProcess, which passes the error mode on
        [Diagnostics.Process]::Start($info)
    } finally {
        [MacroPedalTest.ErrorMode]::SetErrorMode($previous) | Out-Null
    }
}
$failures = New-Object System.Collections.Generic.List[string]
function Check([bool]$Ok, [string]$What) {
    if ($Ok) { Write-Host "PASS  $What" } else { Write-Host "FAIL  $What"; $failures.Add($What) }
}

$Setup = (Resolve-Path $Setup).Path
if (Get-Process ($exeName -replace '\.exe$') -ErrorAction SilentlyContinue) {
    throw 'A Configurator is running. Quit it (tray > Quit) first.'
}
if (Test-Path $uninstallKey) { throw 'The Configurator is already installed for this user; uninstall it first.' }
if (Get-RunValue) { throw "A Start with Windows entry already exists; turn it off in the Configurator first." }

$work = Join-Path ([IO.Path]::GetTempPath()) ('macropedal-installer-test-' + [guid]::NewGuid())
$dir = Join-Path $work 'MacroPedal'
New-Item -ItemType Directory $work | Out-Null
$settingsBackup = Join-Path $work 'settings.reg'
# reg.exe reports even success on stderr, which Windows PowerShell 5.1 turns
# into a terminating error under 'Stop'; run it through cmd to keep it quiet.
function Invoke-Reg([string]$Arguments) {
    & cmd.exe /c "reg.exe $Arguments >nul 2>nul"
    $LASTEXITCODE -eq 0
}
$hadSettings = Invoke-Reg "export `"$settingsKey`" `"$settingsBackup`" /y"

$app = $null
try {
    # --- Install ----------------------------------------------------------------
    $p = Start-Process $Setup -Wait -PassThru -ArgumentList @(
        '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART',
        "/DIR=`"$dir`"", '/TASKS=startwithwindows', "/LOG=`"$work\install.log`"")
    Check ($p.ExitCode -eq 0) "installer exits 0 (got $($p.ExitCode))"
    $exe = Join-Path $dir $exeName
    foreach ($f in $exeName, 'Qt6Bluetooth.dll', 'Qt6SerialPort.dll', 'platforms\qwindows.dll',
                   'vcruntime140.dll', 'msvcp140.dll', 'qml\QtQuick\Controls\qmldir',
                   'licenses\LICENSE.txt', 'licenses\LGPL-3.0-only.txt',
                   'licenses\GPL-3.0-only.txt', 'licenses\THIRD-PARTY-NOTICES.txt') {
        Check (Test-Path (Join-Path $dir $f)) "installs $f"
    }
    if (Test-Path $exe) {
        Check ((Get-Item $exe).VersionInfo.ProductVersion -eq $version) "exe reports version $version"
    }
    Check (Test-Path $shortcut) 'creates the Start menu shortcut'
    Check ((Get-RunValue) -eq "`"$exe`" --tray") 'Start with Windows runs the installed exe with --tray'
    Check (Test-Path $uninstallKey) 'registers an uninstaller'

    # --- Launch -----------------------------------------------------------------
    if (Test-Path $exe) {
        $app = Start-Configurator $exe
        Start-Sleep -Seconds $LaunchSeconds
        $app.Refresh()
        $exitText = if ($app.HasExited) { 'exited with 0x{0:X8}' -f $app.ExitCode } else { 'running' }
        Check (-not $app.HasExited) "Configurator starts and keeps running ($exitText)"
        if (-not $app.HasExited) {
            # Every Qt DLL must come from the install folder, not a Qt on PATH.
            $qt = @($app.Modules | Where-Object { $_.ModuleName -like 'Qt6*.dll' })
            $foreign = @($qt | Where-Object { -not $_.FileName.StartsWith($dir, [StringComparison]::OrdinalIgnoreCase) })
            Check ($qt.Count -gt 0 -and $foreign.Count -eq 0) `
                "loads its $($qt.Count) Qt DLLs from the install folder ($($foreign.Count) from elsewhere)"
        }
    }

    # --- Uninstall (with the Configurator still running) -------------------------
    $uninstaller = Join-Path $dir 'unins000.exe'
    if (Test-Path $uninstaller) {
        # The uninstaller re-launches itself from %TEMP%, so wait for its effects.
        Start-Process $uninstaller -Wait -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART' | Out-Null
        try { Wait-Until { -not (Test-Path $uninstallKey) -and -not (Test-Path $exe) } 60 'the uninstaller' }
        catch { Write-Host $_.Exception.Message }
    }
    if ($app) { $app.Refresh() }
    Check ($null -eq $app -or $app.HasExited) 'uninstall stops the running Configurator'
    Check (-not (Test-Path $exe)) 'uninstall removes the exe'
    $left = @(if (Test-Path $dir) { Get-ChildItem -Recurse $dir })
    Check ($left.Count -eq 0) "uninstall leaves no files ($($left.Count) left)"
    Check (-not (Test-Path $shortcut)) 'uninstall removes the Start menu shortcut'
    Check ($null -eq (Get-RunValue)) 'uninstall removes Start with Windows'
    Check (-not (Test-Path $uninstallKey)) 'uninstall removes its uninstall entry'
    Check (-not (Test-Path 'HKCU:\Software\MacroPedal')) 'uninstall removes the Configurator settings'
} finally {
    if ($app -and -not $app.HasExited) { Stop-Process -Id $app.Id -Force -ErrorAction SilentlyContinue }
    # No settings before: drop any the test's Configurator wrote (if the
    # uninstall did not get to run).
    if (-not $hadSettings) { Remove-Item -Recurse -Force 'HKCU:\Software\MacroPedal' -ErrorAction SilentlyContinue }
    if ($hadSettings -and -not (Invoke-Reg "import `"$settingsBackup`"")) {
        # Leave the backup for a manual reg import.
        Write-Warning "Could not restore $settingsKey; run: reg import `"$settingsBackup`""
    } else {
        if (Test-Path "$work\install.log") { Copy-Item "$work\install.log" (Join-Path ([IO.Path]::GetTempPath()) 'macropedal-install.log') }
        Remove-Item -Recurse -Force $work -ErrorAction SilentlyContinue
    }
}

if ($failures.Count) { Write-Host "$($failures.Count) installer check(s) failed"; exit 1 }
Write-Host 'Installer smoke test passed'
