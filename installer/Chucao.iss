; Chucao PDF Reader installer. Build with scripts/package-installer.ps1 so the
; version and the portable folder are generated first.

#ifndef MyVersion
  #define MyVersion "0.0.0"
#endif
#define MyAppName "Chucao PDF Reader"
#define MyAppPublisher "Jorge Andres Brugger"
#define MyAppURL "https://github.com/jabrugger/chucao-pdf-reader"
#define MyAppExeName "Chucao.exe"

[Setup]
AppId={{7C4A3E2B-9D1F-4B6A-8E3C-5F2A1B0D9C47}
AppName={#MyAppName}
AppVersion={#MyVersion}
AppVerName={#MyAppName} {#MyVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}
AppUpdatesURL={#MyAppURL}
VersionInfoVersion={#MyVersion}
DefaultDirName={localappdata}\Programs\Chucao
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
OutputDir=..\dist
OutputBaseFilename=Chucao-{#MyVersion}-setup
SetupIconFile=..\assets\branding\chucao.ico
UninstallDisplayIcon={app}\{#MyAppExeName}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
LicenseFile=..\LICENSE

[Languages]
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"

[Tasks]
Name: "associatepdf"; Description: "Abrir los archivos PDF con Chucao"; GroupDescription: "Integración con Windows:"; Flags: unchecked
Name: "autoupdate"; Description: "Activar la actualización automática de nuevas versiones"; GroupDescription: "Actualizaciones:"; Flags: unchecked
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "..\dist\Chucao-{#MyVersion}-win-x64\*"; DestDir: "{app}"; Flags: recursesubdirs createallsubdirs ignoreversion

[InstallDelete]
; 0.2.0 shipped without the embedded manifest. Remove any external copy left
; next to the executable so it can never override the one inside the EXE.
Type: files; Name: "{app}\Chucao.exe.manifest"

[UninstallDelete]
Type: files; Name: "{app}\Chucao.exe.manifest"

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{group}\Desinstalar Chucao"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Registry]
; Always register Chucao in OpenWithProgids and RegisteredApplications so Windows 10/11
; lists it in "Abrir con" and Default Apps without stealing an existing default.
Root: HKCU; Subkey: "Software\Classes\Chucao.PDF"; ValueType: string; ValueName: ""; ValueData: "Documento PDF"
Root: HKCU; Subkey: "Software\Classes\Chucao.PDF\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: """{app}\{#MyAppExeName}"",0"
Root: HKCU; Subkey: "Software\Classes\Chucao.PDF\Application"; ValueType: string; ValueName: "ApplicationName"; ValueData: "{#MyAppName}"
Root: HKCU; Subkey: "Software\Classes\Chucao.PDF\Application"; ValueType: string; ValueName: "ApplicationIcon"; ValueData: """{app}\{#MyAppExeName}"",0"
Root: HKCU; Subkey: "Software\Classes\Chucao.PDF\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\{#MyAppExeName}"" ""%1"""
Root: HKCU; Subkey: "Software\Classes\Applications\{#MyAppExeName}\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\{#MyAppExeName}"" ""%1"""; Flags: uninsdeletekey
Root: HKCU; Subkey: "Software\Classes\Applications\{#MyAppExeName}\SupportedTypes"; ValueType: none; ValueName: ".pdf"
Root: HKCU; Subkey: "Software\Classes\.pdf\OpenWithProgids"; ValueType: none; ValueName: "Chucao.PDF"
Root: HKCU; Subkey: "Software\ChucaoPDFReader"; ValueType: string; ValueName: ""; ValueData: ""; Flags: uninsdeletekey
Root: HKCU; Subkey: "Software\ChucaoPDFReader\Capabilities"; ValueType: string; ValueName: "ApplicationName"; ValueData: "{#MyAppName}"
Root: HKCU; Subkey: "Software\ChucaoPDFReader\Capabilities"; ValueType: string; ValueName: "ApplicationDescription"; ValueData: "Lector de PDF rápido y con una interfaz limpia."
Root: HKCU; Subkey: "Software\ChucaoPDFReader\Capabilities\FileAssociations"; ValueType: string; ValueName: ".pdf"; ValueData: "Chucao.PDF"
Root: HKCU; Subkey: "Software\RegisteredApplications"; ValueType: string; ValueName: "{#MyAppName}"; ValueData: "Software\ChucaoPDFReader\Capabilities"; Flags: uninsdeletevalue
Root: HKCU; Subkey: "Software\Classes\.pdf"; ValueType: string; ValueName: ""; ValueData: "Chucao.PDF"; Tasks: associatepdf

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "Abrir {#MyAppName}"; Flags: nowait postinstall skipifsilent shellexec
Filename: "{app}\{#MyAppExeName}"; Parameters: "{code:RelaunchParameters}"; Flags: nowait postinstall skipifnotsilent shellexec; Check: ShouldRelaunchAfterSilentUpdate

[Code]
const
  SHCNE_ASSOCCHANGED = $08000000;
  SHCNF_IDLIST = $0000;

function ShouldRelaunchAfterSilentUpdate: Boolean;
begin
  Result := ExpandConstant('{param:RELAUNCH|0}') = '1';
end;

// Only versions up to 0.2.28 send RELAUNCHARGS. Setup drops the quotes around the
// path, so restore them when the whole value is one existing document.
function RelaunchParameters(Param: String): String;
begin
  Result := ExpandConstant('{param:RELAUNCHARGS|}');
  if (Result <> '') and (Pos('"', Result) = 0) and FileExists(Result) then
    Result := AddQuotes(Result);
end;

procedure SHChangeNotify(EventId: Longint; Flags: Longint; Item1: Longint; Item2: Longint);
  external 'SHChangeNotify@shell32.dll stdcall';

procedure NotifyAssociations;
begin
  SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, 0, 0);
end;

procedure EnableAutoUpdateSettings;
var
  SettingsDir, SettingsFile, FirstLine, Content: String;
  Lines: TArrayOfString;
  I: Integer;
  HasUpdates, HasAutoUpdate, ValidExisting: Boolean;
begin
  SettingsDir := ExpandConstant('{localappdata}\ChucaoPDFReader');
  SettingsFile := SettingsDir + '\settings.dat';
  ForceDirectories(SettingsDir);
  ValidExisting := False;
  if FileExists(SettingsFile) and LoadStringsFromFile(SettingsFile, Lines) and (GetArrayLength(Lines) >= 2) then
  begin
    FirstLine := Lines[0];
    if (Length(FirstLine) >= 3) and (Ord(FirstLine[1]) = $EF) and (Ord(FirstLine[2]) = $BB) and (Ord(FirstLine[3]) = $BF) then
      Delete(FirstLine, 1, 3);
    if Trim(FirstLine) = 'ChucaoSettings 1' then
    begin
      ValidExisting := True;
      Lines[0] := 'ChucaoSettings 1';
      HasUpdates := False;
      HasAutoUpdate := False;
      for I := 1 to GetArrayLength(Lines) - 1 do
      begin
        if Pos('updates=', Trim(Lines[I])) = 1 then
        begin
          Lines[I] := 'updates=1';
          HasUpdates := True;
        end
        else if Pos('auto_update=', Trim(Lines[I])) = 1 then
        begin
          Lines[I] := 'auto_update=1';
          HasAutoUpdate := True;
        end;
      end;
      Content := '';
      for I := 0 to GetArrayLength(Lines) - 1 do
      begin
        if Trim(Lines[I]) <> '' then
          Content := Content + Trim(Lines[I]) + #10;
      end;
      if not HasUpdates then
        Content := Content + 'updates=1' + #10;
      if not HasAutoUpdate then
        Content := Content + 'auto_update=1' + #10;
      SaveStringToFile(SettingsFile, Content, False);
    end;
  end;
  if not ValidExisting then
  begin
    Content :=
      'ChucaoSettings 1' + #10 +
      'theme=light' + #10 +
      'restore=0' + #10 +
      'outline=1' + #10 +
      'updates=1' + #10 +
      'auto_update=1' + #10 +
      'updates_last=0' + #10;
    SaveStringToFile(SettingsFile, Content, False);
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  ProgId: String;
  ErrorCode: Integer;
begin
  if CurStep = ssPostInstall then
  begin
    NotifyAssociations;
    if WizardIsTaskSelected('autoupdate') and not WizardSilent then
      EnableAutoUpdateSettings;
    if WizardIsTaskSelected('associatepdf') and not WizardSilent then
    begin
      if RegQueryStringValue(HKCU,
           'Software\Microsoft\Windows\CurrentVersion\Explorer\FileExts\.pdf\UserChoice',
           'ProgId', ProgId) and (CompareText(ProgId, 'Chucao.PDF') <> 0) then
      begin
        if MsgBox('Windows mantiene otra aplicación predeterminada para los archivos PDF (' + ProgId + ').' + #13#10 + #13#10 +
                  'Chucao quedó registrado: ¿querés abrir Configuración de aplicaciones predeterminadas para elegirlo ahora?',
                  mbConfirmation, MB_YESNO) = IDYES then
          ShellExec('open', 'ms-settings:defaultapps', '', '', SW_SHOWNORMAL, ewNoWait, ErrorCode);
      end;
    end;
  end;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  ProgId: String;
begin
  if CurUninstallStep = usUninstall then
  begin
    // Clear Windows' UserChoice only after the user confirms uninstall and before
    // any files are deleted. If deletion fails, abort before removing Chucao.PDF
    // or Chucao.exe so UserChoice is never left pointing at missing targets.
    if RegQueryStringValue(HKCU,
         'Software\Microsoft\Windows\CurrentVersion\Explorer\FileExts\.pdf\UserChoice',
         'ProgId', ProgId) and (CompareText(ProgId, 'Chucao.PDF') = 0) then
    begin
      if not RegDeleteKeyIncludingSubkeys(HKCU,
           'Software\Microsoft\Windows\CurrentVersion\Explorer\FileExts\.pdf\UserChoice') then
      begin
        if not UninstallSilent then
          MsgBox('No se pudo quitar la asociación predeterminada de PDF en Windows. Se cancela la desinstalación para no dejar archivos rotos.',
                 mbError, MB_OK);
        Abort;
      end;
    end;
    // Only clear the extension default when it still points to Chucao.
    if RegQueryStringValue(HKCU, 'Software\Classes\.pdf', '', ProgId) and
       (CompareText(ProgId, 'Chucao.PDF') = 0) then
      RegDeleteValue(HKCU, 'Software\Classes\.pdf', '');
    RegDeleteValue(HKCU, 'Software\Classes\.pdf\OpenWithProgids', 'Chucao.PDF');
    RegDeleteKeyIncludingSubkeys(HKCU, 'Software\Classes\Chucao.PDF');
    NotifyAssociations;
  end;
end;
