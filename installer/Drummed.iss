; Drummed v0.0.2.1 · Build 19 · 2026-11-28 · Pre-Alpha
; Installer fuer Drummed (Inno Setup 6 oder 7). Aufbau wie RoutedMidi.
; Updates: gleiche AppId -> neue Version ersetzt die alte (Einstellungen in %APPDATA%\Drummed bleiben erhalten).
; AppVersion und AppBuild werden von build.bat automatisch uebergeben.
#define AppName "Drummed"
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
DefaultDirName={autopf}\{#AppName}
UsePreviousAppDir=yes
UsePreviousGroup=yes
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
german.ReaperRunning=Reaper ist noch geoeffnet.%n%nBitte Reaper zuerst schliessen und dann auf "Wiederholen" klicken.
english.ReaperRunning=Reaper is still running.%n%nPlease close Reaper first, then click "Retry".

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Components: app
Name: "resetcache"; Description: "Reaper-Plugin-Liste zuruecksetzen (Reaper sucht beim naechsten Start alle Plugins neu) - empfohlen"; GroupDescription: "Reaper:"

[InstallDelete]
; Altes Plugin immer komplett entfernen, bevor das neue kopiert wird (keine alten Reste)
Type: filesandordirs; Name: "{commoncf64}\VST3\{#AppName}.vst3"
Type: files; Name: "{userappdata}\REAPER\reaper-vstplugins64.ini"; Tasks: resetcache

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
  StartPage: TInputOptionWizardPage;

// Reaper muss geschlossen sein, sonst sind Plugin-Dateien gesperrt
function InitializeSetup(): Boolean;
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

// Abschluss-Auswahl: nur beenden, Standalone starten oder DAW (Reaper) starten
procedure InitializeWizard();
begin
  StartPage := CreateInputOptionPage(wpInstalling,
    'Installation abgeschlossen', 'Was soll jetzt passieren?',
    'Bitte auswählen:', True, False);
  StartPage.Add('Nur beenden');
  StartPage.Add('Standalone-App starten');
  StartPage.Add('DAW (Reaper) starten');
  StartPage.SelectedValueIndex := 0;
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  ResultCode: Integer;
  ReaperExe: String;
begin
  if CurStep <> ssDone then
    Exit;

  case StartPage.SelectedValueIndex of
    1:
      begin
        if WizardIsComponentSelected('app') then
          ExecAsOriginalUser(ExpandConstant('{app}\{#AppName}.exe'), '', '', SW_SHOW, ewNoWait, ResultCode);
      end;
    2:
      begin
        ReaperExe := ExpandConstant('{autopf64}\REAPER (x64)\reaper.exe');
        if FileExists(ReaperExe) then
          ExecAsOriginalUser(ReaperExe, '', '', SW_SHOW, ewNoWait, ResultCode)
        else
          MsgBox('Reaper wurde am Standardort nicht gefunden. Bitte starte Reaper von Hand.', mbInformation, MB_OK);
      end;
  end;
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
