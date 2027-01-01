; Drummed v0.0.15.0 · Build 97 · 2027-01-01 · Pre-Alpha
; Installer fuer Drummed (Inno Setup 6 oder 7). Aufbau wie RoutedMidi.
; Updates: gleiche AppId -> neue Version ersetzt die alte (Einstellungen in %APPDATA%\Drummed bleiben erhalten).
; AppVersion und AppBuild werden von build.bat automatisch uebergeben.
#define AppName "Drummed"
; Name bis 28.11.2026, gleiche Plugin-Kennung. Heisst der Programmordner noch so, zieht das Setup nach Drummed um (Build 97, siehe [Code])
#define OldName "DrumEditor"
#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef AppBuild
  #define AppBuild "dev"
#endif
#define Build "..\build\Drummed_artefacts\Release"

[Setup]
; AppId NIE aendern, sonst erkennt der Installer die alte Version nicht als Update
AppId={{67A1E2A3-336F-446D-95FD-5863DDDEECF0}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion} (Build {#AppBuild})
VersionInfoVersion={#AppVersion}
AppPublisher=Housi Guntern (Instagram / TikTok @housi_666)
AppContact=Instagram / TikTok @housi_666
AppSupportURL=https://www.instagram.com/housi_666/
AppCopyright=(c) Housi Guntern - Instagram / TikTok @housi_666
VersionInfoCompany=Housi Guntern (@housi_666)
VersionInfoCopyright=(c) Housi Guntern - Instagram / TikTok @housi_666
VersionInfoDescription=Drummed Setup - Housi Guntern (@housi_666)
VersionInfoProductName=Drummed
AppPublisherURL=https://github.com/housi666/Drummed
AppUpdatesURL=https://github.com/housi666/Drummed/releases
; Bisheriger Ordner bleibt (selbst gewählt), ausser er heisst noch wie das alte Produkt: dann {autopf}\Drummed
DefaultDirName={code:ProgramDir}
UsePreviousAppDir=no
UsePreviousGroup=no
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
OutputDir=Output
OutputBaseFilename=Drummed-Setup-v{#AppVersion}-Build{#AppBuild}
UninstallDisplayIcon={app}\{#AppName}.exe
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern
; Laufende App / Reaper erkennen und zum Schliessen auffordern
CloseApplications=yes
Compression=lzma2
SolidCompression=yes

[Languages]
Name: "german"; MessagesFile: "compiler:Languages\German.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Types]
Name: "full"; Description: "Komplett (App + Plugin)"
Name: "custom"; Description: "Benutzerdefiniert"; Flags: iscustom

[Components]
Name: "app"; Description: "Standalone-App"; Types: full custom
Name: "vst3"; Description: "VST3-Plugin (Reaper, ...)"; Types: full custom

[CustomMessages]
german.ReaperRunning=Reaper ist noch geöffnet.%n%nBitte Reaper zuerst schliessen und dann auf "Wiederholen" klicken.
english.ReaperRunning=Reaper is still running.%n%nPlease close Reaper first, then click "Retry".
german.FinishAsk=Wie weiter?
english.FinishAsk=What next?
german.FinishClose=Schliessen
english.FinishClose=Close
german.FinishDaw=DAW öffnen (Reaper)
english.FinishDaw=Open DAW (Reaper)
german.FinishApp=Standalone öffnen (Drummed)
english.FinishApp=Open standalone (Drummed)

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Components: app

[InstallDelete]
; Altes Plugin immer komplett entfernen, bevor das neue kopiert wird (keine alten Reste)
Type: filesandordirs; Name: "{commoncf64}\VST3\{#AppName}.vst3"
; Altes Plugin unter dem Namen DrumEditor ersetzen (sonst zweimal dasselbe Plugin in Reaper). Nur dann Reapers
; Plugin-Liste still zurücksetzen (Reaper erstellt sie neu), danach nie wieder
Type: filesandordirs; Name: "{commoncf64}\VST3\{#OldName}.vst3"; Components: vst3
Type: files; Name: "{userappdata}\REAPER\reaper-vstplugins64.ini"; Check: OldVersionFound

[Files]
Source: "{#Build}\Standalone\{#AppName}.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion
Source: "{#Build}\VST3\{#AppName}.vst3\*"; DestDir: "{commoncf64}\VST3\{#AppName}.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\{#AppName}.vst3"
Type: filesandordirs; Name: "{app}"
Type: files; Name: "{userappdata}\REAPER\reaper-vstplugins64.ini"

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#AppName}.exe"; Components: app
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppName}.exe"; Tasks: desktopicon

[Code]
var
  HadOldVersion: Boolean;
  PreviousDir: String;
  FinishAskLabel: TNewStaticText;
  CloseRadio, DawRadio, AppRadio: TNewRadioButton;

function OldVersionFound(): Boolean;
begin
  Result := HadOldVersion;
end;

function OldProgramDir(): String;
begin
  Result := ExpandConstant('{autopf}\{#OldName}');
end;

// Ordner der letzten Installation (von Inno Setup in der Registry vermerkt)
function ProgramDir(Param: String): String;
begin
  if (PreviousDir <> '') and (CompareText(RemoveBackslashUnlessRoot(PreviousDir), OldProgramDir()) <> 0) then
    Result := PreviousDir
  else
    Result := ExpandConstant('{autopf}\{#AppName}');
end;

// Nach dem Umzug: nur die eigenen Dateien aus dem alten Ordner entfernen. Liegt sonst noch etwas darin, bleibt der Ordner stehen
procedure RemoveOldProgramDir();
var
  Dir, Group: String;
begin
  Dir := OldProgramDir();
  if (CompareText(RemoveBackslashUnlessRoot(PreviousDir), Dir) <> 0) or (CompareText(ExpandConstant('{app}'), Dir) = 0) then
    Exit;
  DeleteFile(Dir + '\{#AppName}.exe');
  DeleteFile(Dir + '\{#OldName}.exe');
  DeleteFile(Dir + '\unins000.exe');
  DeleteFile(Dir + '\unins000.dat');
  DeleteFile(Dir + '\unins000.msg');
  RemoveDir(Dir);
  Group := ExpandConstant('{autoprograms}\{#OldName}');
  DeleteFile(Group + '\{#AppName}.lnk');
  DeleteFile(Group + '\{#OldName}.lnk');
  RemoveDir(Group);
end;

// Reaper muss geschlossen sein, sonst sind Plugin-Dateien gesperrt
function InitializeSetup(): Boolean;
begin
  Result := True;
  if not RegQueryStringValue(HKA, ExpandConstant('Software\Microsoft\Windows\CurrentVersion\Uninstall\{#SetupSetting("AppId")}_is1'),
                             'Inno Setup: App Path', PreviousDir) then
    PreviousDir := '';
  while FindWindowByClassName('REAPERwnd') <> 0 do
  begin
    if MsgBox(ExpandConstant('{cm:ReaperRunning}'), mbError, MB_RETRYCANCEL) = IDCANCEL then
    begin
      Result := False;
      Exit;
    end;
  end;
end;

// Liegt das Plugin noch unter dem alten Namen da? Vor dem Entfernen geprüft
procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssInstall then
    HadOldVersion := WizardIsComponentSelected('vst3')
      and DirExists(ExpandConstant('{commoncf64}\VST3\{#OldName}.vst3'));
  if CurStep = ssPostInstall then
    RemoveOldProgramDir();
end;

// Abschlussfenster: Schliessen, DAW öffnen oder Standalone öffnen
function FindReaper(): String;
var
  Dir: String;
begin
  Result := '';
  if (RegQueryStringValue(HKLM64, 'SOFTWARE\REAPER', '', Dir) or RegQueryStringValue(HKCU, 'SOFTWARE\REAPER', '', Dir))
     and FileExists(AddBackslash(Dir) + 'reaper.exe') then
    Result := AddBackslash(Dir) + 'reaper.exe'
  else if FileExists(ExpandConstant('{commonpf64}\REAPER (x64)\reaper.exe')) then
    Result := ExpandConstant('{commonpf64}\REAPER (x64)\reaper.exe')
  else if FileExists(ExpandConstant('{commonpf64}\REAPER\reaper.exe')) then
    Result := ExpandConstant('{commonpf64}\REAPER\reaper.exe');
end;

function AddFinishRadio(const Text: String): TNewRadioButton;
begin
  Result := TNewRadioButton.Create(WizardForm);
  Result.Parent := WizardForm.FinishedPage;
  Result.Caption := Text;
  Result.Visible := False;
end;

procedure InitializeWizard();
begin
  FinishAskLabel := TNewStaticText.Create(WizardForm);
  FinishAskLabel.Parent := WizardForm.FinishedPage;
  FinishAskLabel.Caption := ExpandConstant('{cm:FinishAsk}');
  FinishAskLabel.Visible := False;
  CloseRadio := AddFinishRadio(ExpandConstant('{cm:FinishClose}'));
  DawRadio   := AddFinishRadio(ExpandConstant('{cm:FinishDaw}'));
  AppRadio   := AddFinishRadio(ExpandConstant('{cm:FinishApp}'));
  CloseRadio.Checked := True;
end;

procedure PlaceFinishRadio(Radio: TNewRadioButton; var Y: Integer);
begin
  Radio.SetBounds(WizardForm.FinishedLabel.Left, Y, WizardForm.FinishedLabel.Width, ScaleY(20));
  Radio.Visible := True;
  Y := Y + ScaleY(24);
end;

procedure CurPageChanged(CurPageID: Integer);
var
  Y: Integer;
begin
  // Verlangt Windows einen Neustart, zeigt Inno dort die eigene Auswahl
  if (CurPageID <> wpFinished) or WizardForm.YesRadio.Visible then
    Exit;

  Y := WizardForm.FinishedLabel.Top + WizardForm.FinishedLabel.Height + ScaleY(12);
  FinishAskLabel.Left := WizardForm.FinishedLabel.Left;
  FinishAskLabel.Top := Y;
  FinishAskLabel.Visible := True;
  Y := Y + ScaleY(22);

  PlaceFinishRadio(CloseRadio, Y);
  if WizardIsComponentSelected('vst3') and (FindReaper() <> '') then
    PlaceFinishRadio(DawRadio, Y);
  if WizardIsComponentSelected('app') then
    PlaceFinishRadio(AppRadio, Y);
end;

function NextButtonClick(CurPageID: Integer): Boolean;
var
  Target: String;
  ErrorCode: Integer;
begin
  Result := True;
  if CurPageID <> wpFinished then
    Exit;

  Target := '';
  if DawRadio.Visible and DawRadio.Checked then
    Target := FindReaper()
  else if AppRadio.Visible and AppRadio.Checked then
    Target := ExpandConstant('{app}\{#AppName}.exe');

  // Als normaler Benutzer starten, nicht mit den Administratorrechten des Installers
  if Target <> '' then
    if not ExecAsOriginalUser(Target, '', ExtractFileDir(Target), SW_SHOWNORMAL, ewNoWait, ErrorCode) then
      MsgBox(SysErrorMessage(ErrorCode), mbError, MB_OK);
end;

function InitializeUninstall(): Boolean;
begin
  Result := True;
  while FindWindowByClassName('REAPERwnd') <> 0 do
  begin
    if MsgBox(ExpandConstant('{cm:ReaperRunning}'), mbError, MB_RETRYCANCEL) = IDCANCEL then
    begin
      Result := False;
      Exit;
    end;
  end;
end;
