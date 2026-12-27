; SPDX-License-Identifier: GPL-3.0-or-later
; Copyright (C) Jubayer Hossain
; Suborno IME - simple Inno Setup installer (stock wizard, no images).
; Small file size first: LZMA2 ultra solid compression, no wizard
; bitmaps, no 1x/2x screen assets. App/TSF/engine files come from the
; same staging directory the native installer used.

#ifndef StagingDir
  #define StagingDir "..\..\dist\staging-x64"
#endif
#ifndef OutputDir
  #define OutputDir "..\..\dist\installer"
#endif
#ifndef MyAppVersion
  #define MyAppVersion "0.1.0"
#endif

#define MyAppName "Suborno"
#define MyAppPublisher "Jubayer Hossain"
#define MyAppExeName "Suborno.exe"
#define MyTsfDllName "SubornoIME.dll"

[Setup]
AppId={{7A9E4B21-6C3D-4F8A-9B12-5D4E8F2C1A09}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
VersionInfoVersion={#MyAppVersion}.0
VersionInfoProductName=Suborno IME
VersionInfoProductVersion={#MyAppVersion}.0
VersionInfoDescription=Suborno IME Bangla Input Setup (x64)
DefaultDirName={autopf64}\{#MyAppName}
DefaultGroupName={#MyAppName}
DisableDirPage=yes
DisableReadyPage=yes
DisableProgramGroupPage=yes
; EULA page (owner 2026-12-28); wizard language is English.
; No EN|বাংলা toggle button: it overlapped the wizard header and
; its caption rewrites raised a TList error on the tasks page.
LicenseFile=EULA.txt
OutputDir={#OutputDir}
OutputBaseFilename=Suborno-Setup-x64
SetupIconFile={#StagingDir}\assets\icons\suborno.ico
UninstallDisplayIcon={app}\assets\icons\suborno.ico
UninstallDisplayName=Suborno IME
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
PrivilegesRequired=admin
; Never block on open apps and never demand a restart: the old TSF DLL
; is renamed aside in [Code] before files are copied, so Inno never
; needs RestartReplace for it.
CloseApplications=no
RestartApplications=no
AlwaysRestart=no
RestartIfNeededByRun=no
ChangesAssociations=yes
SetupLogging=yes
AllowNoIcons=yes

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Messages]
WelcomeLabel1=Welcome to Suborno
WelcomeLabel2=My language, my right; my writing, my strength%n%nPress Next and Suborno will be installed or updated. No app needs to close and no restart is needed. Your settings and learnt words stay. It starts in English; pick Avro from the Top Bar for Bangla.
FinishedHeadingLabel=Done! Suborno is ready
FinishedLabel=Installation complete. It starts in English. Pick Avro from the Top Bar and type: amar  ->  আমার
ButtonNext=Next >
ButtonBack=< Back
ButtonCancel=Cancel
ButtonFinish=Start typing Bangla
ButtonInstall=Install

[Tasks]
Name: "desktopicon"; Description: "Create a desktop icon"

[Files]
Source: "{#StagingDir}\{#MyAppExeName}"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#StagingDir}\{#MyTsfDllName}"; DestDir: "{app}"; Flags: ignoreversion 64bit
Source: "{#StagingDir}\SubornoTsfCleanup.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#StagingDir}\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#StagingDir}\docs\KEYBOARD_LAYOUTS.md"; DestDir: "{app}\docs"; Flags: ignoreversion 
Source: "{#StagingDir}\docs\LICENSE_COMPLIANCE.md"; DestDir: "{app}\docs"; Flags: ignoreversion 
Source: "{#StagingDir}\docs\Suborno-Guide.pdf"; DestDir: "{app}\docs"; Flags: ignoreversion
Source: "{#StagingDir}\assets\dictionaries\autocorrect.sbd"; DestDir: "{app}\assets\dictionaries"; Flags: ignoreversion
Source: "{#StagingDir}\assets\suggestion\lexicon.pack"; DestDir: "{app}\assets\suggestion"; Flags: ignoreversion
Source: "{#StagingDir}\assets\suggestion\nextword.tsv"; DestDir: "{app}\assets\suggestion"; Flags: ignoreversion
Source: "{#StagingDir}\assets\suggestion\provenance.json"; DestDir: "{app}\assets\suggestion"; Flags: ignoreversion
Source: "{#StagingDir}\assets\layouts\bn-khipro.mim"; DestDir: "{app}\assets\layouts"; Flags: ignoreversion
Source: "{#StagingDir}\assets\fonts\NotoSansBengali.ttf"; DestDir: "{app}\assets\fonts"; Flags: ignoreversion
Source: "{#StagingDir}\assets\fonts\NotoSansBengali.ttf"; DestDir: "{autofonts}"; FontInstall: "Noto Sans Bengali"; Flags: onlyifdoesntexist uninsneveruninstall
Source: "{#StagingDir}\assets\fonts\OFL.txt"; DestDir: "{app}\licenses"; DestName: "NotoSansBengali-OFL.txt"; Flags: ignoreversion
Source: "{#StagingDir}\assets\icons\*"; DestDir: "{app}\assets\icons"; Flags: ignoreversion recursesubdirs

[Icons]
Name: "{group}\Suborno IME"; Filename: "{app}\{#MyAppExeName}"; IconFilename: "{app}\assets\icons\suborno.ico"
Name: "{group}\Suborno Guide"; Filename: "{app}\docs\Suborno-Guide.pdf"
Name: "{group}\Suborno Settings"; Filename: "{app}\{#MyAppExeName}"; Parameters: "--settings"; IconFilename: "{app}\assets\icons\suborno.ico"
Name: "{group}\Suborno On-Screen Keyboard"; Filename: "{app}\{#MyAppExeName}"; Parameters: "--osk"; IconFilename: "{app}\assets\icons\suborno.ico"
Name: "{group}\{cm:UninstallProgram,{#MyAppName}}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\Suborno IME"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon; IconFilename: "{app}\assets\icons\suborno.ico"

[Registry]
; .sbd association: ProgId only, never steal another app's UserChoice.
Root: HKCR; Subkey: "Suborno.BinaryDictionary"; ValueType: string; ValueName: ""; ValueData: "Suborno Binary Dictionary"; Flags: uninsdeletekey
Root: HKCR; Subkey: "Suborno.BinaryDictionary\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\{#MyAppExeName},0"
Root: HKCR; Subkey: "Suborno.BinaryDictionary\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\{#MyAppExeName}"" --verify-dictionary ""%1"""
Root: HKCR; Subkey: ".sbd\OpenWithProgids"; ValueType: string; ValueName: "Suborno.BinaryDictionary"; ValueData: ""; Flags: uninsdeletevalue

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "Launch Suborno"; Flags: nowait postinstall skipifsilent runasoriginaluser

[UninstallDelete]
Type: files; Name: "{app}\*.delete-*"
Type: files; Name: "{app}\assets\dictionaries\*.delete-*"
Type: files; Name: "{app}\assets\suggestion\*.delete-*"
Type: files; Name: "{app}\assets\layouts\*.delete-*"
Type: files; Name: "{app}\assets\fonts\*.delete-*"
Type: files; Name: "{app}\assets\icons\*.delete-*"
Type: files; Name: "{app}\docs\*.delete-*"
Type: files; Name: "{app}\licenses\*.delete-*"
Type: dirifempty; Name: "{app}\assets\icons"
Type: dirifempty; Name: "{app}\assets\fonts"
Type: dirifempty; Name: "{app}\assets\dictionaries"
Type: dirifempty; Name: "{app}\assets\suggestion"
Type: dirifempty; Name: "{app}\assets\layouts"
Type: dirifempty; Name: "{app}\assets"
Type: dirifempty; Name: "{app}\docs"
Type: dirifempty; Name: "{app}\licenses"
Type: dirifempty; Name: "{app}"

[Code]
var
  ProvisionFailed: Boolean;

function ExecQuiet(const Filename, Params: String; AsOriginalUser: Boolean): Integer;
var
  ResultCode: Integer;
begin
  Result := -1;
  if AsOriginalUser and (not IsUninstaller) then
  begin
    if ExecAsOriginalUser(Filename, Params, '', SW_HIDE, ewWaitUntilTerminated, ResultCode) then
      Result := ResultCode;
  end
  else if Exec(Filename, Params, '', SW_HIDE, ewWaitUntilTerminated, ResultCode) then
    Result := ResultCode;
end;

procedure QuitHost(const AppDir: String);
begin
  if FileExists(AppDir + '\{#MyAppExeName}') then
    ExecQuiet(AppDir + '\{#MyAppExeName}', '--quit', True);
end;

{ Rename a possibly-locked binary aside to a unique name so Inno can
  write the new file without RestartReplace (no restart prompt). The
  renamed copy is deleted now if possible, else left for uninstall
  cleanup; open apps keep the old DLL mapped until they restart. }
procedure RenameAside(const Path: String);
var
  Aside: String;
begin
  if not FileExists(Path) then
    Exit;
  Aside := Path + '.delete-' + IntToStr(Random(1000000000));
  if RenameFile(Path, Aside) then
    DeleteFile(Aside);
end;

procedure RenameAsideTree(const Dir: String);
var
  FindRec: TFindRec;
begin
  if FindFirst(Dir + '\*', FindRec) then
  begin
    try
      repeat
        if (FindRec.Name <> '.') and (FindRec.Name <> '..') then
        begin
          if (FindRec.Attributes and FILE_ATTRIBUTE_DIRECTORY) <> 0 then
            RenameAsideTree(Dir + '\' + FindRec.Name)
          else if Pos('.delete-', FindRec.Name) = 0 then
            RenameAside(Dir + '\' + FindRec.Name);
        end;
      until not FindNext(FindRec);
    finally
      FindClose(FindRec);
    end;
  end;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  AppDir: String;
begin
  Result := '';
  NeedsRestart := False;
  AppDir := WizardDirValue;
  QuitHost(AppDir);
  if FileExists(AppDir + '\{#MyTsfDllName}') then
    ExecQuiet(ExpandConstant('{sys}\regsvr32.exe'),
      '/u /s "' + AppDir + '\{#MyTsfDllName}"', False);
  { Rename EVERY installed file aside, not just binaries: the TSF DLL
    memory-maps autocorrect.sbd / lexicon.pack in open apps, so Inno
    hit "DeleteFile failed; code 5. Access is denied" on
    autocorrect.sbd and forced Skip (PC video 2026-12-27). Renaming
    a locked/mapped file succeeds where deleting it fails, so the
    upgrade never blocks and never shows an error dialog. }
  RenameAsideTree(AppDir);
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  AppDir: String;
  Code: Integer;
begin
  if CurStep <> ssPostInstall then
    Exit;
  AppDir := ExpandConstant('{app}');
  Code := ExecQuiet(ExpandConstant('{sys}\regsvr32.exe'),
    '/s "' + AppDir + '\{#MyTsfDllName}"', False);
  if Code <> 0 then
  begin
    ProvisionFailed := True;
    Log('TSF DLL registration failed, exit=' + IntToStr(Code));
    Exit;
  end;
  { Enable + default the Bangla profile for the user who launched
    Setup, not the elevated admin account. }
  Code := ExecQuiet(AppDir + '\{#MyAppExeName}', '--provision-input', True);
  if Code <> 0 then
  begin
    ProvisionFailed := True;
    Log('Input provisioning failed, exit=' + IntToStr(Code));
  end;
end;

function GetCustomSetupExitCode: Integer;
begin
  if ProvisionFailed then
    Result := 1
  else
    Result := 0;
end;


function InitializeUninstall: Boolean;
var
  AppDir: String;
begin
  Result := True;
  AppDir := ExpandConstant('{app}');
  QuitHost(AppDir);
  if FileExists(AppDir + '\SubornoTsfCleanup.exe') then
    ExecQuiet(AppDir + '\SubornoTsfCleanup.exe',
      '"' + AppDir + '" --restore-default-input', False);
  if FileExists(AppDir + '\{#MyTsfDllName}') then
    ExecQuiet(ExpandConstant('{sys}\regsvr32.exe'),
      '/u /s "' + AppDir + '\{#MyTsfDllName}"', False);
  { Only app files: renaming unins000.exe/.dat would break Inno's own
    uninstall bookkeeping and leave files behind (CI-proven). }
  RenameAside(AppDir + '\{#MyTsfDllName}');
  RenameAside(AppDir + '\{#MyAppExeName}');
  RenameAside(AppDir + '\SubornoTsfCleanup.exe');
  RenameAsideTree(AppDir + '\assets');
end;
