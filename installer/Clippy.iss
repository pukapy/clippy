; =====================================================================================================================
;  Clippy · installer/Clippy.iss
;
;  The Windows installer (Inno Setup 6.5 or later). Per user, so no administrator rights: Clippy goes to
;  %LOCALAPPDATA%\Programs\Clippy, gets a Start menu entry and an entry under Settings > Apps, and can start with
;  Windows. Installing again upgrades in place. The history in %LOCALAPPDATA%\Clippy is never touched, unless the user
;  asks the uninstaller to delete it.
;
;  Built by scripts/package.ps1, locally and in the release workflow, from the staged app folder (the build output
;  without debug symbols, plus THIRD-PARTY-NOTICES.md):
;    ISCC.exe /DAppVersion=1.2.3 /DSourceDir=<staged app folder> /DOutputDir=<dist> installer\Clippy.iss
; =====================================================================================================================

#ifndef AppVersion
  #error Pass the version: ISCC /DAppVersion=1.2.3
#endif
#ifndef SourceDir
  #error Pass the app folder: ISCC /DSourceDir=<the staged app folder that holds Clippy.exe>
#endif
#ifndef OutputDir
  #define OutputDir "..\dist"
#endif

#define AppName "Clippy"
#define AppExe "Clippy.exe"
#define AppPublisher "pukapy"
#define AppUrl "https://github.com/pukapy/clippy"
#define RunKey "Software\Microsoft\Windows\CurrentVersion\Run"
#define MessageWindowClass "Clippy.MessageWindow"

[Setup]
; AppId ties every version of Clippy to the same Settings > Apps entry: never change it.
AppId={{6E3F2B8A-4C1D-4F7E-9B2A-7D5C8E1F0A93}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#AppPublisher}
AppPublisherURL={#AppUrl}
AppSupportURL={#AppUrl}/issues
AppUpdatesURL={#AppUrl}/releases
AppCopyright=Copyright (C) 2026 {#AppPublisher}
VersionInfoVersion={#AppVersion}.0
VersionInfoProductName={#AppName}
VersionInfoDescription={#AppName} Setup

; Per user, nothing to choose: %LOCALAPPDATA%\Programs\Clippy and the user's Start menu.
PrivilegesRequired=lowest
DefaultDirName={autopf}\{#AppName}
DisableDirPage=yes
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.19041

; Looks: the modern wizard, light or dark like Windows, with Clippy's icon.
WizardStyle=modern dynamic
WizardImageFile=WizardImage-100.png,WizardImage-200.png
WizardSmallImageFile=WizardSmallImage-100.png,WizardSmallImage-200.png
SetupIconFile=..\src\Clippy\Assets\Clippy.ico
UninstallDisplayIcon={app}\{#AppExe}
UninstallDisplayName={#AppName}

; Output.
OutputDir={#OutputDir}
OutputBaseFilename=Clippy-v{#AppVersion}-setup-x64
Compression=lzma2/max
SolidCompression=yes

; A running Clippy is closed by the [Code] below; the Restart Manager is the fallback for anything else in use.
CloseApplications=yes
RestartApplications=no

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "startup"; Description: "Start Clippy when I sign in to Windows"

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Excludes: "*.pdb,*.lib,*.exp"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\{#AppExe}"; Comment: "Search everything you copied"

[Registry]
; The same value Clippy's own "Start with Windows" switch writes, so the two always agree.
Root: HKCU; Subkey: "{#RunKey}"; ValueType: string; ValueName: "{#AppName}"; ValueData: """{app}\{#AppExe}"" --background"; Flags: uninsdeletevalue; Tasks: startup

[Run]
Filename: "{app}\{#AppExe}"; Description: "Open Clippy"; Flags: nowait postinstall skipifsilent

[Code]
var
  WasRunning: Boolean;  { Clippy was running before an upgrade: a silent upgrade starts it again }

{ Asks a running Clippy to quit, the way Windows asks a program to close (it saves and exits), and waits up to
  ten seconds for it. Returns whether one was running. }
function CloseClippy(): Boolean;
var
  ResultCode, Waited: Integer;
begin
  Result := FindWindowByClassName('{#MessageWindowClass}') <> 0;
  if not Result then
    Exit;
  Exec(ExpandConstant('{sys}\taskkill.exe'), '/IM {#AppExe}', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
  Waited := 0;
  while (FindWindowByClassName('{#MessageWindowClass}') <> 0) and (Waited < 10000) do
  begin
    Sleep(250);
    Waited := Waited + 250;
  end;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  WasRunning := CloseClippy();
  Result := '';
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  ResultCode: Integer;
begin
  { An interactive install offers "Open Clippy" on its last page; a silent upgrade (winget, say) brings back the
    Clippy it closed, quietly in the tray. }
  if (CurStep = ssDone) and WizardSilent() and WasRunning then
    Exec(ExpandConstant('{app}\{#AppExe}'), '--background', '', SW_SHOWNORMAL, ewNoWait, ResultCode);
end;

function InitializeUninstall(): Boolean;
begin
  CloseClippy();
  Result := True;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Command, History: String;
begin
  if CurUninstallStep = usUninstall then
  begin
    { Clippy's own "Start with Windows" switch writes the Run value too: remove it whoever wrote it, as long as it
      starts this copy. }
    if RegQueryStringValue(HKCU, '{#RunKey}', '{#AppName}', Command) and
       (Pos(Lowercase(ExpandConstant('{app}')), Lowercase(Command)) > 0) then
      RegDeleteValue(HKCU, '{#RunKey}', '{#AppName}');
  end;

  if CurUninstallStep = usPostUninstall then
  begin
    History := ExpandConstant('{localappdata}\{#AppName}');
    if DirExists(History) and not UninstallSilent() and
       (MsgBox('Also delete your clipboard history?' + #13#10#13#10 +
               'If you keep it, it stays on this PC, encrypted, and Clippy picks it up again when you reinstall. ' +
               'Deleting it removes every clip, pinned ones included, for good.',
               mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES) then
      DelTree(History, True, True, True);
  end;
end;
