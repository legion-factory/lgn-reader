; LgnReader per-user Windows Installer (Inno Setup 6)
; Installs to %LOCALAPPDATA%\Programs\LgnReader without admin privileges.
; Settings remain in %LOCALAPPDATA%\LegionFactory\LgnReader\settings.ini
; (shared with non-portable ZIP installs and preserved across upgrades/uninstall).

#ifndef MyAppVersion
  #define MyAppVersion "0.2.1"
#endif

[Setup]
AppId={{B7E4F3D2-6C1A-4E8B-9F2D-8A3E5C1B4D70}
AppName=LgnReader
AppVersion={#MyAppVersion}
AppVerName=LgnReader {#MyAppVersion}
AppPublisher=Legion Factory
AppPublisherURL=https://legion-factory.dev
AppSupportURL=https://github.com/legion-factory/lgn-reader
AppUpdatesURL=https://github.com/legion-factory/lgn-reader/releases
DefaultDirName={localappdata}\Programs\LgnReader
DisableProgramGroupPage=yes
OutputDir=..
OutputBaseFilename=LgnReader-{#MyAppVersion}-Windows-x64-Setup
SetupIconFile=..\resources\icons\lgnreader.ico
UninstallDisplayIcon={app}\LgnReader.exe
UninstallDisplayName=LgnReader
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
LicenseFile=..\LICENSE\lgnreader.txt
CloseApplications=yes
RestartApplications=no
ChangesEnvironment=yes
ChangesAssociations=yes

; Per-user install, zero admin rights required
PrivilegesRequired=lowest

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "addtopath"; Description: "Add LgnReader to your user PATH (recommended for CLI & AI agents)"; GroupDescription: "System Integration:"
Name: "associatemd"; Description: "Associate .md and .markdown files with LgnReader"; GroupDescription: "File Associations:"
Name: "associatetxt"; Description: "Associate .txt files with LgnReader"; GroupDescription: "File Associations:"
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "..\deploy\*"; DestDir: "{app}"; Excludes: "install.ps1,uninstall.ps1"; Flags: ignoreversion recursesubdirs createallsubdirs


[Icons]
; Placed directly in user Start Menu Programs so Flow Launcher and Windows Search find "lgn" immediately
Name: "{userprograms}\LgnReader"; Filename: "{app}\LgnReader.exe"; WorkingDir: "{app}"; Comment: "LgnReader - AI-Native Markdown Reader & Editor"
Name: "{userdesktop}\LgnReader"; Filename: "{app}\LgnReader.exe"; WorkingDir: "{app}"; Comment: "LgnReader - AI-Native Markdown Reader & Editor"; Tasks: desktopicon

[Registry]
; App Paths (Win+R -> LgnReader, ShellExecute)
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\App Paths\LgnReader.exe"; ValueType: string; ValueName: ""; ValueData: "{app}\LgnReader.exe"; Flags: uninsdeletekey
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\App Paths\LgnReader.exe"; ValueType: string; ValueName: "Path"; ValueData: "{app}"; Flags: uninsdeletekey

; Optional .md and .markdown file associations (HKCU, matching install.ps1 ProgId)
Root: HKCU; Subkey: "Software\Classes\LgnReader.Markdown"; ValueType: string; ValueName: ""; ValueData: "Markdown Document (LgnReader)"; Flags: uninsdeletekey; Tasks: associatemd
Root: HKCU; Subkey: "Software\Classes\LgnReader.Markdown\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: """{app}\LgnReader.exe"",0"; Flags: uninsdeletekey; Tasks: associatemd
Root: HKCU; Subkey: "Software\Classes\LgnReader.Markdown\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\LgnReader.exe"" ""%1"""; Flags: uninsdeletekey; Tasks: associatemd

Root: HKCU; Subkey: "Software\Classes\.md"; ValueType: string; ValueName: ""; ValueData: "LgnReader.Markdown"; Flags: uninsdeletevalue; Tasks: associatemd
Root: HKCU; Subkey: "Software\Classes\.md\OpenWithProgids"; ValueType: string; ValueName: "LgnReader.Markdown"; ValueData: ""; Flags: uninsdeletevalue; Tasks: associatemd
Root: HKCU; Subkey: "Software\Classes\.markdown"; ValueType: string; ValueName: ""; ValueData: "LgnReader.Markdown"; Flags: uninsdeletevalue; Tasks: associatemd
Root: HKCU; Subkey: "Software\Classes\.markdown\OpenWithProgids"; ValueType: string; ValueName: "LgnReader.Markdown"; ValueData: ""; Flags: uninsdeletevalue; Tasks: associatemd

[Run]
Filename: "{app}\LgnReader.exe"; Description: "{cm:LaunchProgram,LgnReader}"; Flags: nowait postinstall skipifsilent

[Code]
const
  EnvironmentKey = 'Environment';

procedure RunTxtAssociation(const Action: String);
var
  PowerShell, Script, Params: String;
  ResultCode: Integer;
begin
  Script := ExpandConstant('{app}\txt-association.ps1');
  PowerShell := ExpandConstant('{win}\System32\WindowsPowerShell\v1.0\powershell.exe');
  if IsWin64 and not Is64BitInstallMode then
    PowerShell := ExpandConstant('{win}\Sysnative\WindowsPowerShell\v1.0\powershell.exe');
  Params := '-NoProfile -NonInteractive -ExecutionPolicy Bypass -File "' + Script + '" -Action ' + Action;
  if Action = 'Install' then
    Params := Params + ' -ExePath "' + ExpandConstant('{app}\LgnReader.exe') + '"';
  if not Exec(PowerShell, Params, '', SW_HIDE, ewWaitUntilTerminated, ResultCode) then
    RaiseException('Could not start Windows PowerShell to update the .txt file association.');
  if ResultCode <> 0 then
    RaiseException('Could not update the .txt file association. PowerShell exit code: ' + IntToStr(ResultCode));
end;

function NormalizePathEntry(const S: string): string;
var
  R: string;
begin
  R := Trim(S);
  while (Length(R) > 1) and (R[Length(R)] = '\') do
    Delete(R, Length(R), 1);
  Result := R;
end;

procedure AddToUserPath(const DirPath: string);
var
  Paths, NormTarget, Part, NewPaths: string;
  P: Integer;
  Found: Boolean;
begin
  NormTarget := NormalizePathEntry(DirPath);
  if NormTarget = '' then
    Exit;

  if not RegQueryStringValue(HKCU, EnvironmentKey, 'Path', Paths) then
    Paths := '';

  Found := False;
  NewPaths := '';
  while Paths <> '' do
  begin
    P := Pos(';', Paths);
    if P > 0 then
    begin
      Part := Copy(Paths, 1, P - 1);
      Delete(Paths, 1, P);
    end
    else
    begin
      Part := Paths;
      Paths := '';
    end;

    Part := Trim(Part);
    if Part <> '' then
    begin
      if CompareText(NormalizePathEntry(Part), NormTarget) = 0 then
        Found := True;
      if NewPaths <> '' then
        NewPaths := NewPaths + ';';
      NewPaths := NewPaths + Part;
    end;
  end;

  if not Found then
  begin
    if NewPaths <> '' then
      NewPaths := NewPaths + ';';
    NewPaths := NewPaths + NormTarget;
    RegWriteExpandStringValue(HKCU, EnvironmentKey, 'Path', NewPaths);
  end;
end;

procedure RemoveFromUserPath(const DirPath: string);
var
  Paths, NormTarget, Part, NewPaths: string;
  P: Integer;
begin
  NormTarget := NormalizePathEntry(DirPath);
  if NormTarget = '' then
    Exit;

  if not RegQueryStringValue(HKCU, EnvironmentKey, 'Path', Paths) then
    Exit;

  NewPaths := '';
  while Paths <> '' do
  begin
    P := Pos(';', Paths);
    if P > 0 then
    begin
      Part := Copy(Paths, 1, P - 1);
      Delete(Paths, 1, P);
    end
    else
    begin
      Part := Paths;
      Paths := '';
    end;

    Part := Trim(Part);
    if (Part <> '') and (CompareText(NormalizePathEntry(Part), NormTarget) <> 0) then
    begin
      if NewPaths <> '' then
        NewPaths := NewPaths + ';';
      NewPaths := NewPaths + Part;
    end;
  end;

  RegWriteExpandStringValue(HKCU, EnvironmentKey, 'Path', NewPaths);
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if (CurStep = ssPostInstall) and WizardIsTaskSelected('addtopath') then
    AddToUserPath(ExpandConstant('{app}'));
  if (CurStep = ssPostInstall) and WizardIsTaskSelected('associatetxt') then
    RunTxtAssociation('Install');
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if (CurUninstallStep = usUninstall) and
     RegKeyExists(HKCU, 'Software\LegionFactory\LgnReaderTxtAssociation') then
    RunTxtAssociation('Uninstall');
  if CurUninstallStep = usPostUninstall then
    RemoveFromUserPath(ExpandConstant('{app}'));
end;
