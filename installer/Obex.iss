; Obex Password Vault installer (Inno Setup 6).
;
; Per-user install without administrator rights. "Start with Windows" is
; enabled on a fresh install only; upgrades keep whatever the user chose. A
; silent upgrade starts Obex again, in the background, only if it was running.
; Uninstalling removes the startup entry, the settings and the Windows Hello
; data, but never the vault or its backups.
;
; Built by build.ps1, which passes /DBuildDir=<folder with Obex.exe>.

#define AppVersion "1.0.3"
#define AppName "Obex Password Vault"
#define RunKey "Software\Microsoft\Windows\CurrentVersion\Run"
#define StartupApprovedKey "Software\Microsoft\Windows\CurrentVersion\Explorer\StartupApproved\Run"

#ifndef BuildDir
  #define BuildDir "..\build\app"
#endif

[Setup]
AppId={{28D2F73F-EC91-4998-BF7A-0513857BB5C3}
AppName={#AppName}
AppVerName={#AppName} {#AppVersion}
AppVersion={#AppVersion}
AppPublisher=VitomDev
AppPublisherURL=https://github.com/VitomDev/Obex-Password-Vault
AppSupportURL=https://github.com/VitomDev/Obex-Password-Vault/issues
AppCopyright=Copyright (c) 2026 VitomDev
VersionInfoVersion={#AppVersion}
VersionInfoCompany=VitomDev
VersionInfoDescription={#AppName} - Local password manager Setup
DefaultDirName={localappdata}\Programs\{#AppName}
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
OutputBaseFilename=ObexSetup
SetupIconFile=..\assets\obex.ico
UninstallDisplayIcon={app}\Obex.exe
UninstallDisplayName={#AppName}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
LicenseFile=..\LICENSE
; Obex is closed by the code below, through its own window.
CloseApplications=no

[Messages]
; Shown above the license on the wizard's license page.
LicenseLabel3=Obex is free and open source. If you paid for it, you were scammed: the official download is only at github.com/VitomDev. Please read the license below and accept it to continue.

[Files]
Source: "{#BuildDir}\Obex.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\Obex.exe"

[Run]
Filename: "{app}\Obex.exe"; Description: "Launch {#AppName}"; Flags: nowait postinstall skipifsilent
; Silent installs (Vitool Box): a fresh one opens Obex to create the vault, and
; an upgrade brings back, quietly, an Obex that was running. With --background
; the window only opens if there's no vault yet.
Filename: "{app}\Obex.exe"; Parameters: "--background"; Flags: nowait; Check: WizardSilent and (WasRunning or FreshInstall)

[UninstallDelete]
; The vault (vault.obex) and the Backups folder stay on purpose.
Type: files; Name: "{localappdata}\{#AppName}\hello.dat"

[Code]
var
  IsUpgrade: Boolean;
  ObexWasRunning: Boolean;

// Obex closes cleanly (tray icon, shortcut, clipboard) when its window gets WM_CLOSE.
procedure CloseRunningObex;
var
  Window: HWND;
  Attempts: Integer;
begin
  Window := FindWindowByClassName('ObexPasswordVaultTray');
  if Window = 0 then Exit;
  ObexWasRunning := True;
  PostMessage(Window, 16 { WM_CLOSE }, 0, 0);
  Attempts := 0;
  while (FindWindowByClassName('ObexPasswordVaultTray') <> 0) and (Attempts < 50) do
  begin
    Sleep(100);
    Attempts := Attempts + 1;
  end;
  // Give the process a moment to exit after its window is gone.
  Sleep(300);
end;

function WasRunning: Boolean;
begin
  Result := ObexWasRunning;
end;

function FreshInstall: Boolean;
begin
  Result := not IsUpgrade;
end;

function InitializeSetup: Boolean;
begin
  // AppId starts with an escaped brace ("{{"); ExpandConstant turns it into one.
  IsUpgrade := RegKeyExists(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Uninstall\' + ExpandConstant('{#SetupSetting("AppId")}') + '_is1');
  Result := True;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  CloseRunningObex;
  Result := '';
end;

function AutostartCommand: String;
begin
  Result := '"' + ExpandConstant('{app}\Obex.exe') + '" --background';
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then
  begin
    if not IsUpgrade then
      // Fresh install: Start with Windows is on by default.
      RegWriteStringValue(HKCU, '{#RunKey}', '{#AppName}', AutostartCommand)
    else if RegValueExists(HKCU, '{#RunKey}', '{#AppName}') then
      // Upgrade: keep the user's choice, only refresh the path.
      RegWriteStringValue(HKCU, '{#RunKey}', '{#AppName}', AutostartCommand);
  end;
end;

function InitializeUninstall: Boolean;
begin
  CloseRunningObex;
  Result := True;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usUninstall then
  begin
    RegDeleteValue(HKCU, '{#RunKey}', '{#AppName}');
    RegDeleteValue(HKCU, '{#StartupApprovedKey}', '{#AppName}');
    RegDeleteKeyIncludingSubkeys(HKCU, 'Software\{#AppName}');
  end;
end;
