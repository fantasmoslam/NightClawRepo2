; SPDX-License-Identifier: GPL-3.0-only
; NightClaw PC's Windows installer (Inno Setup 7, https://jrsoftware.org/isinfo.php).
; Built by the installer job in .github/workflows/nightclaw-pc.yml from the Windows build's folder:
;   ISCC.exe /DBuildDir=<build\nightclaw-pc> /DAppVersion=<version> /O<output folder> desktop\installer\NightClaw.iss
;
; It installs for the current Windows user only, in %LOCALAPPDATA%\Programs\NightClaw, with no admin prompt. It can't go
; in Program Files: Surge XT runs in its portable layout beside the app and saves the user's own patches and
; settings in Surge\SurgeXTUserData inside the app's folder, which must stay writable.
;
; What an update or uninstall keeps:
;   - NightClaw's settings (%APPDATA%\NightClaw) and SAURUS designs (Documents\NightClaw\SAURUS): never touched.
;   - Surge\SurgeXTUserData: the user's own patches are never installed or removed by this script, so they stay.
;     SurgeXTUserDefaults.xml (Surge's settings) is installed only when missing and never uninstalled.
;   - Surge\SurgeXTUserData\Patches\Dylan (the 15 shipped presets), Surge's factory data and everything else
;     NightClaw ships: replaced by each install, removed by uninstall.

#ifndef BuildDir
  #define BuildDir "..\..\build\nightclaw-pc"
#endif
#ifndef AppVersion
  #define AppVersion "0.5.0"
#endif

[Setup]
; (AppId identifies the installation for updates and the uninstaller: never change it)
AppId={{3E6E6D9A-DD85-499B-9EFA-05BC0042DFE4}
AppName=NightClaw
AppVersion={#AppVersion}
AppPublisher=fantasmoslam
AppPublisherURL=https://github.com/fantasmoslam/nightclawrepo2
AppSupportURL=https://github.com/fantasmoslam/nightclawrepo2
AppUpdatesURL=https://github.com/fantasmoslam/nightclawrepo2
SetupArchitecture=x64
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=lowest
DefaultDirName={userpf}\NightClaw
DisableDirPage=auto
DefaultGroupName=NightClaw
DisableProgramGroupPage=yes
; (GPL-3.0 needs no acceptance to run the program: shown for information, not as an agreement)
InfoBeforeFile={#BuildDir}\LICENSE.txt
OutputBaseFilename=NightClaw-Setup-{#AppVersion}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName=NightClaw
; (the setup program's own icon; the shortcuts and the installed-apps entry take NightClaw.exe's, which carries the same one)
SetupIconFile=..\icon\NightClaw.ico
UninstallDisplayIcon={app}\NightClaw.exe
CloseApplications=yes
RestartApplications=no
SetupLogging=yes

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; Flags: unchecked

[Files]
; Everything the Windows build makes, except its screenshots and Surge's user folder (below)
Source: "{#BuildDir}\*"; DestDir: "{app}"; Excludes: "\interface-preview,\Surge\SurgeXTUserData,\nightclaw-error.txt"; Flags: ignoreversion recursesubdirs createallsubdirs
; The shipped presets: Surge's User category
Source: "{#BuildDir}\Surge\SurgeXTUserData\Patches\Dylan\*"; DestDir: "{app}\Surge\SurgeXTUserData\Patches\Dylan"; Flags: ignoreversion recursesubdirs createallsubdirs
; Surge's settings, with NightClaw's skin as default: only on a first install, and kept by uninstall
Source: "{#BuildDir}\Surge\SurgeXTUserData\SurgeXTUserDefaults.xml"; DestDir: "{app}\Surge\SurgeXTUserData"; Flags: onlyifdoesntexist uninsneveruninstall

[Icons]
Name: "{autoprograms}\NightClaw"; Filename: "{app}\NightClaw.exe"; WorkingDir: "{app}"
Name: "{autodesktop}\NightClaw"; Filename: "{app}\NightClaw.exe"; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
Filename: "{app}\NightClaw.exe"; Description: "Open NightClaw"; WorkingDir: "{app}"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
; (written by NightClaw only if it fails to start)
Type: files; Name: "{app}\nightclaw-error.txt"

[Code]
{ NightClaw needs .NET Framework 4.8 (release 528040 or later), part of Windows 10 May 2019 and every Windows 11 }
function InitializeSetup(): Boolean;
var
  Release: Cardinal;
begin
  Result := RegQueryDWordValue(HKEY_LOCAL_MACHINE, 'SOFTWARE\Microsoft\NET Framework Setup\NDP\v4\Full', 'Release', Release)
    and (Release >= 528040);
  if not Result then
    SuppressibleMsgBox('NightClaw needs Microsoft .NET Framework 4.8, which this PC does not have.' + #13#10 + #13#10 +
      'Install it with Windows Update, or from https://dotnet.microsoft.com/download/dotnet-framework/net48, then run this installer again.',
      mbCriticalError, MB_OK, IDOK);
end;
