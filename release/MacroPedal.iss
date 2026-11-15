; Inno Setup script for the MacroPedal Configurator.
;
; Compiled by release\build-release.ps1, which stages the windeployqt'd MSVC
; build and passes:
;   /DAppVersion=1.2.3   the release version
;   /DSourceDir=...      the staged Configurator folder (exe, Qt, CRT, licences)
;   /DOutputDir=...      where the setup .exe goes
;
; The installer is unsigned (release-notes.md explains the SmartScreen
; warning to users). It
; installs per user, without UAC, into %LOCALAPPDATA%\Programs\MacroPedal,
; because Start with Windows is a per-user Run entry anyway.

#ifndef AppVersion
  #error Pass /DAppVersion=x.y.z
#endif
#ifndef SourceDir
  #error Pass /DSourceDir=<staged Configurator folder>
#endif
#ifndef OutputDir
  #define OutputDir "."
#endif

#define AppName "MacroPedal Configurator"
#define AppExe "MacroPedalConfigurator.exe"
; Must match StartWithWindows::kValueName and its command line in
; configurator\src\app\StartWithWindows.cpp, so the Configurator's own Start with
; Windows switch sees and edits the entry the installer writes.
#define RunValueName "MacroPedal Configurator"
#define RunKey "Software\Microsoft\Windows\CurrentVersion\Run"

[Setup]
; Never change AppId: it is how upgrades find the installed copy.
AppId={{6C1B7E52-3F0A-4D8E-9B1C-5A2E7F4D9C31}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher=MacroPedal contributors
AppPublisherURL=https://github.com/JebadiahParillo/MacroPedal
AppSupportURL=https://github.com/JebadiahParillo/MacroPedal/issues
VersionInfoVersion={#AppVersion}
VersionInfoProductName={#AppName}
DefaultDirName={autopf}\MacroPedal
DefaultGroupName=MacroPedal
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
; Qt 6 needs Windows 10 1809 or later.
MinVersion=10.0.17763
OutputDir={#OutputDir}
OutputBaseFilename=MacroPedal-Configurator-{#AppVersion}-setup
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\{#AppExe}
UninstallDisplayName={#AppName}
; The Configurator keeps its exe and Qt DLLs open: close it before replacing them.
CloseApplications=force
RestartApplications=no

[Tasks]
Name: "startwithwindows"; Description: "Start with Windows (keeps automatic Profile switching running in the tray)"; GroupDescription: "Options:"
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\{#AppExe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[Registry]
; The same entry the Configurator writes from Settings > Start with Windows.
Root: HKCU; Subkey: "{#RunKey}"; ValueType: string; ValueName: "{#RunValueName}"; ValueData: """{app}\{#AppExe}"" --tray"; Tasks: startwithwindows
; Remove the Configurator's settings on uninstall (Profiles live on the Controller).
Root: HKCU; Subkey: "Software\MacroPedal"; Flags: dontcreatekey uninsdeletekey

[Run]
Filename: "{app}\{#AppExe}"; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent

[UninstallRun]
; Stop the Configurator so its files can be removed.
Filename: "{sys}\taskkill.exe"; Parameters: "/F /IM {#AppExe}"; Flags: runhidden; RunOnceId: "StopConfigurator"

[Code]
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  // The Configurator may have turned Start with Windows on after install, so the
  // [Registry] entry alone would not clean it up.
  if CurUninstallStep = usPostUninstall then
    RegDeleteValue(HKEY_CURRENT_USER, '{#RunKey}', '{#RunValueName}');
end;
