; Copyright (C) 2026 Fation Coga
; SPDX-License-Identifier: LicenseRef-Proprietary
; This file is part of wxAppCreator (private source; see LICENSE.md).
;
; Inno Setup script for wxAppCreator + optional bundled C++ libraries (wxAppCreator-libs.zip).
; Mirrors CogaF win-installer-kit conventions:
;   - Admin mode    -> Program Files\wxAppCreator  (and HKLM env vars)
;   - Per-user mode -> %LOCALAPPDATA%\Programs\wxAppCreator (and HKCU env vars)
;   - Static vs Dynamic build chooser (skipped automatically if only one variant is packaged)
;   - Independent checks for:
;       1) Libraries already installed on this PC
;       2) Library environment variables already configured
;       3) Optional launch of Dependency Doctor after install

#define AppName "wxAppCreator"
#define AppIdValue "{9D4B3A21-7C18-4E6A-B8E1-6A9D2C4F5011}"

#ifndef SharedKitDir
  #define SharedKitDir GetEnv("COGAF_INSTALLER_KIT")
  #if SharedKitDir == ""
    #if FileExists("..\..\win-installer-kit\shared_setup.iss")
      #define SharedKitDir "..\..\win-installer-kit"
    #else
      #define SharedKitDir "deps\win-installer-kit"
    #endif
  #endif
#endif

#define AppExe "wxappcreator.exe"
#define CliExe "wxappcreator-cli.exe"
#ifndef AppVersion
  #define AppVersion "0.1.0"
#endif
#ifndef AppVersionNum
  #define AppVersionNum "0.1.0.0"
#endif
#ifndef RepoDir
  #define RepoDir ".."
#endif
#ifndef BuildsDir
  #define BuildsDir RepoDir + "\Builds"
#endif
#ifndef RedistDir
  #define RedistDir RepoDir + "\installer\redist"
#endif
#ifndef RuntimeX64
  #define RuntimeX64 "14.0.0"
#endif
#ifndef RuntimeX86
  #define RuntimeX86 "14.0.0"
#endif
#ifndef HaveX64Static
  #define HaveX64Static "1"
#endif
#ifndef HaveX64Dynamic
  #define HaveX64Dynamic "0"
#endif
#ifndef HaveX86
  #define HaveX86 "0"
#endif

[Setup]
AppId={{#AppIdValue}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher=Fation Coga
AppContact=coga.fation@gmail.com
AppCopyright=Copyright (C) 2026 Fation Coga
VersionInfoVersion={#AppVersionNum}
DefaultDirName={autopf}\{#AppName}
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
UninstallDisplayIcon={app}\{#AppExe}
UninstallDisplayName={#AppName}
LicenseFile={#RepoDir}\LICENSE.md
SetupIconFile={#RepoDir}\art\app.ico
OutputDir={#RepoDir}\installer\Output
OutputBaseFilename=wxAppCreator {#AppVersion} setup
#include SharedKitDir + "\shared_setup.iss"

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[CustomMessages]
english.LinkTitle=Static or dynamic build
english.LinkDescription=Choose which compiled variant of wxAppCreator to install.
english.LinkExplain=Static: wxWidgets and runtime libraries are linked inside the executables (single-file deployment, recommended).%n%nDynamic: smaller executables paired with wxWidgets/library DLLs beside them.
english.LinkStatic=Static - standalone executables (recommended)
english.LinkDynamic=Dynamic - executables + DLLs
english.RuntimeStatus=Installing Microsoft Visual C++ Runtime...
english.DesktopIcon=Create Desktop shortcut

[Tasks]
Name: "desktopicon"; Description: "{cm:DesktopIcon}"; Flags: unchecked

[InstallDelete]
Type: files; Name: "{app}\*.dll"; Check: IsStatic

[Files]
; ---- Compiled wxAppCreator GUI + CLI binaries --------------------------------
#if HaveX64Static == "1"
Source: "{#BuildsDir}\x64\Release\{#AppExe}"; DestDir: "{app}"; Flags: ignoreversion; Check: Is64BitInstallMode and IsStatic
Source: "{#BuildsDir}\x64\Release\{#CliExe}"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist; Check: Is64BitInstallMode and IsStatic
Source: "{#BuildsDir}\x64\Release\*.dll"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist; Check: Is64BitInstallMode and IsStatic
#endif
#if HaveX64Dynamic == "1"
Source: "{#BuildsDir}\x64\Release_DLL\{#AppExe}"; DestDir: "{app}"; Flags: ignoreversion; Check: Is64BitInstallMode and IsDynamic
Source: "{#BuildsDir}\x64\Release_DLL\{#CliExe}"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist; Check: Is64BitInstallMode and IsDynamic
Source: "{#BuildsDir}\x64\Release_DLL\*.dll"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist; Check: Is64BitInstallMode and IsDynamic
#endif
Source: "{#RedistDir}\vc_redist.x64.exe"; DestDir: "{tmp}"; Flags: deleteafterinstall skipifsourcedoesntexist; Check: Is64BitInstallMode and RuntimeNeeded

#if HaveX86 == "1"
Source: "{#BuildsDir}\Win32\Release\{#AppExe}"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist; Check: (not Is64BitInstallMode) and IsStatic
Source: "{#BuildsDir}\Win32\Release\{#CliExe}"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist; Check: (not Is64BitInstallMode) and IsStatic
Source: "{#BuildsDir}\Win32\Release\*.dll"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist; Check: (not Is64BitInstallMode) and IsStatic
Source: "{#BuildsDir}\Win32\Release_DLL\{#AppExe}"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist; Check: (not Is64BitInstallMode) and IsDynamic
Source: "{#BuildsDir}\Win32\Release_DLL\{#CliExe}"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist; Check: (not Is64BitInstallMode) and IsDynamic
Source: "{#BuildsDir}\Win32\Release_DLL\*.dll"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist; Check: (not Is64BitInstallMode) and IsDynamic
Source: "{#RedistDir}\vc_redist.x86.exe"; DestDir: "{tmp}"; Flags: deleteafterinstall skipifsourcedoesntexist; Check: (not Is64BitInstallMode) and RuntimeNeeded
#endif

; ---- wxAppCreator catalog, templates, tools & docs ---------------------------
Source: "{#RepoDir}\libraries\*"; DestDir: "{app}\libraries"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#RepoDir}\modules\*"; DestDir: "{app}\modules"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#RepoDir}\presets\*"; DestDir: "{app}\presets"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#RepoDir}\skeleton\*"; DestDir: "{app}\skeleton"; Excludes: ".git\*,.vs\*,Builds\*,obj\*"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#RepoDir}\tools\*"; DestDir: "{app}\tools"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#RepoDir}\art\*"; DestDir: "{app}\art"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#RepoDir}\docs\*"; DestDir: "{app}\docs"; Flags: ignoreversion recursesubdirs createallsubdirs skipifsourcedoesntexist
Source: "{#RepoDir}\VERSION"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#RepoDir}\LICENSE.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#RepoDir}\CHANGELOG.md"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist
Source: "{#RepoDir}\README.md"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist
Source: "{#RepoDir}\installer\wxAppCreator.cfg.default"; DestDir: "{app}"; DestName: "wxAppCreator.cfg"; Permissions: users-modify; Flags: onlyifdoesntexist

; Bundle standalone 7zr.exe for zero-dependency .7z extraction on target PCs
Source: "{#RedistDir}\7zr.exe"; DestDir: "{app}\installer"; Flags: ignoreversion skipifsourcedoesntexist

; Keep libs_env_wizard.ps1 last so AfterInstall runs after all files and config are staged
Source: "{#RepoDir}\installer\libs_env_wizard.ps1"; DestDir: "{app}\installer"; Flags: ignoreversion; AfterInstall: OnPostFilesInstalled

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#AppExe}"
Name: "{group}\{#AppName} - Dependency Doctor"; Filename: "{app}\{#AppExe}"; Parameters: "--doctor"
Name: "{group}\Configure C++ Library Env Vars"; Filename: "powershell.exe"; Parameters: "-NoProfile -ExecutionPolicy Bypass -STA -File ""{app}\installer\libs_env_wizard.ps1"" -IsAdmin {code:IsAdminFlag} -AppDir ""{app}"""
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[Run]
Filename: "{tmp}\vc_redist.x64.exe"; Parameters: "/install /quiet /norestart"; StatusMsg: "{cm:RuntimeStatus}"; Flags: waituntilterminated; Check: Is64BitInstallMode and IsAdminInstallMode and RuntimeNeeded
#if HaveX86 == "1"
Filename: "{tmp}\vc_redist.x86.exe"; Parameters: "/install /quiet /norestart"; StatusMsg: "{cm:RuntimeStatus}"; Flags: waituntilterminated; Check: (not Is64BitInstallMode) and IsAdminInstallMode and RuntimeNeeded
#endif
Filename: "{app}\{#AppExe}"; Parameters: "{code:DoctorRunParams}"; Description: "Launch {#AppName} Dependency Doctor (download / verify libraries)"; Flags: nowait postinstall skipifsilent; Check: WantDoctorOnFinish
Filename: "{app}\{#AppExe}"; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent; Check: not WantDoctorOnFinish

[Code]
var
  LinkPage: TInputOptionWizardPage;
  LinkPageAvailable: Boolean;
  LibsStatusPage: TInputOptionWizardPage;
  LibsDirPage: TInputDirWizardPage;
  PostSetupRan: Boolean;

function HasBundledLibsArchive: Boolean;
begin
  Result := FileExists(ExpandConstant('{src}\wxAppCreator-libs.7z')) or FileExists(ExpandConstant('{src}\wxAppCreator-libs.zip'));
end;

function SuggestDefaultLibsRoot: String;
var
  V: String;
begin
  V := GetEnv('VC_BOOST');
  if V <> '' then begin
    Result := ExtractFileDir(RemoveBackslash(V));
    if (Result <> '') and DirExists(Result) then Exit;
  end;
  V := GetEnv('WXWIN');
  if V <> '' then begin
    Result := ExtractFileDir(RemoveBackslash(V));
    if (Result <> '') and DirExists(Result) then Exit;
  end;
  if IsAdminInstallMode then
    Result := 'C:\CppLibs'
  else
    Result := ExpandConstant('{localappdata}\CppLibs');
end;

procedure InitializeWizard;
var
  IntroText: String;
begin
  PostSetupRan := False;
  LinkPageAvailable := ({#HaveX64Static} = 1) and ({#HaveX64Dynamic} = 1);
  if LinkPageAvailable then begin
    LinkPage := CreateInputOptionPage(wpSelectDir,
      CustomMessage('LinkTitle'), CustomMessage('LinkDescription'),
      CustomMessage('LinkExplain'), True, False);
    LinkPage.Add(CustomMessage('LinkStatic'));
    LinkPage.Add(CustomMessage('LinkDynamic'));
    if GetPreviousData('Link', 'static') = 'dynamic' then LinkPage.SelectedValueIndex := 1
    else LinkPage.SelectedValueIndex := 0;
  end;

  if HasBundledLibsArchive then
    IntroText := 'A bundled C++ libraries archive (wxAppCreator-libs.7z / .zip) was found next to setup.exe. Specify independently whether your libraries and environment variables are already configured.'
  else
    IntroText := 'No wxAppCreator-libs.7z archive was found beside setup.exe. You can still configure environment variables for existing libraries or use Dependency Doctor to download missing ones.';

  if LinkPageAvailable then
    LibsStatusPage := CreateInputOptionPage(LinkPage.ID,
      'C++ Libraries & Environment Variables',
      'Choose how libraries and environment variables should be handled.',
      IntroText, False, False)
  else
    LibsStatusPage := CreateInputOptionPage(wpSelectDir,
      'C++ Libraries & Environment Variables',
      'Choose how libraries and environment variables should be handled.',
      IntroText, False, False);

  LibsStatusPage.Add('C++ libraries are already installed on this PC');
  LibsStatusPage.Add('Library environment variables are already set');
  LibsStatusPage.Add('Launch Dependency Doctor after setup (download / verify missing libraries)');

  { Smart defaults, respecting prior installer choices when upgrading }
  LibsStatusPage.Values[0] := (GetPreviousData('LibsAlreadyOk', '0') = '1') or ((not HasBundledLibsArchive) and ((GetEnv('WXWIN') <> '') or (GetEnv('VC_BOOST') <> '')));
  LibsStatusPage.Values[1] := (GetPreviousData('EnvVarsAlreadyOk', '0') = '1');
  LibsStatusPage.Values[2] := (GetPreviousData('RunDoctor', '1') = '1');

  LibsDirPage := CreateInputDirPage(LibsStatusPage.ID,
    'C++ Libraries Root Folder',
    'Where C++ libraries live (or should be placed)',
    'Select the root folder for your C++ libraries:',
    False, '');
  LibsDirPage.Add('');
  LibsDirPage.Values[0] := GetPreviousData('LibsRoot', SuggestDefaultLibsRoot);
end;

function LibsAlreadyPresent: Boolean;
begin
  Result := Assigned(LibsStatusPage) and LibsStatusPage.Values[0];
end;

function EnvVarsAlreadySet: Boolean;
begin
  Result := Assigned(LibsStatusPage) and LibsStatusPage.Values[1];
end;

function WantDoctorOnFinish: Boolean;
begin
  Result := Assigned(LibsStatusPage) and LibsStatusPage.Values[2];
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  Result := False;
  if Assigned(LibsDirPage) and (PageID = LibsDirPage.ID) then begin
    { Ask for libs root whenever we need to install/download libs OR configure env vars }
    Result := LibsAlreadyPresent and EnvVarsAlreadySet and (not WantDoctorOnFinish);
  end;
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  if Assigned(LibsDirPage) and (CurPageID = LibsDirPage.ID) then begin
    if not LibsAlreadyPresent then begin
      if HasBundledLibsArchive then
        LibsDirPage.SubCaptionLabel.Caption := 'Select the destination folder where bundled C++ libraries (wxAppCreator-libs.7z) will be extracted:'
      else
        LibsDirPage.SubCaptionLabel.Caption := 'Select the folder where Dependency Doctor should download and build your C++ libraries:';
    end else begin
      LibsDirPage.SubCaptionLabel.Caption := 'Select your existing C++ libraries root folder (scanned for environment variable configuration and Dependency Doctor):';
    end;
  end;
end;

procedure RegisterPreviousData(PreviousDataKey: Integer);
begin
  if LinkPageAvailable then begin
    if LinkPage.SelectedValueIndex = 1 then SetPreviousData(PreviousDataKey, 'Link', 'dynamic')
    else SetPreviousData(PreviousDataKey, 'Link', 'static');
  end;
  if Assigned(LibsStatusPage) then begin
    if LibsStatusPage.Values[0] then SetPreviousData(PreviousDataKey, 'LibsAlreadyOk', '1')
    else SetPreviousData(PreviousDataKey, 'LibsAlreadyOk', '0');
    if LibsStatusPage.Values[1] then SetPreviousData(PreviousDataKey, 'EnvVarsAlreadyOk', '1')
    else SetPreviousData(PreviousDataKey, 'EnvVarsAlreadyOk', '0');
    if LibsStatusPage.Values[2] then SetPreviousData(PreviousDataKey, 'RunDoctor', '1')
    else SetPreviousData(PreviousDataKey, 'RunDoctor', '0');
  end;
  if Assigned(LibsDirPage) then
    SetPreviousData(PreviousDataKey, 'LibsRoot', LibsDirPage.Values[0]);
end;

function IsStatic: Boolean;
begin
  if LinkPageAvailable then Result := (LinkPage.SelectedValueIndex = 0)
  else Result := ({#HaveX64Static} = 1);
end;

function IsDynamic: Boolean;
begin
  Result := not IsStatic;
end;

function IsAdminFlag(Param: String): String;
begin
  if IsAdminInstallMode then Result := '1' else Result := '0';
end;

function DoctorRunParams(Param: String): String;
var
  Root: String;
begin
  Root := Trim(LibsDirPage.Values[0]);
  if Root <> '' then
    Result := '--doctor --libs-root "' + Root + '"'
  else
    Result := '--doctor';
end;

procedure WriteLibsRootToCfg(const CfgFile, LibsRoot: String);
var
  Lines: TArrayOfString;
  NewLines: TArrayOfString;
  I, Count: Integer;
  Replaced: Boolean;
begin
  if (LibsRoot = '') then Exit;
  Replaced := False;
  Count := 0;
  if FileExists(CfgFile) and LoadStringsFromFile(CfgFile, Lines) then begin
    SetArrayLength(NewLines, GetArrayLength(Lines) + 1);
    for I := 0 to GetArrayLength(Lines) - 1 do begin
      if Pos('libs_root=', Lowercase(Lines[I])) = 1 then begin
        NewLines[Count] := 'libs_root=' + LibsRoot;
        Replaced := True;
      end else begin
        NewLines[Count] := Lines[I];
      end;
      Count := Count + 1;
    end;
    if not Replaced then begin
      NewLines[Count] := 'libs_root=' + LibsRoot;
      Count := Count + 1;
    end;
    SetArrayLength(NewLines, Count);
    SaveStringsToFile(CfgFile, NewLines, False);
  end else begin
    SetArrayLength(NewLines, 3);
    NewLines[0] := 'theme=system';
    NewLines[1] := 'accent=#38bdf8';
    NewLines[2] := 'libs_root=' + LibsRoot;
    SaveStringsToFile(CfgFile, NewLines, False);
  end;
end;

procedure ExtractZipArchive(const ZipPath, DestDir: String);
var
  SafeZip, SafeDest, PsCmd: String;
  ResultCode: Integer;
begin
  SafeZip := ZipPath;
  StringChange(SafeZip, '''', '''''');
  SafeDest := DestDir;
  StringChange(SafeDest, '''', '''''');
  { Extract using .NET ZipFile entry-by-entry with overwrite inside a visible PowerShell window }
  PsCmd := '-NoProfile -ExecutionPolicy Bypass -Command "' +
    '$ErrorActionPreference=''Stop''; ' +
    'Add-Type -AssemblyName System.IO.Compression.FileSystem; ' +
    '$zip = [System.IO.Compression.ZipFile]::OpenRead(''' + SafeZip + '''); ' +
    '$dest = [System.IO.Path]::GetFullPath(''' + SafeDest + '''); ' +
    'Write-Host (''Extracting ' + SafeZip + ' -> ' + SafeDest + ' ('' + $zip.Entries.Count + '' entries)...''); ' +
    'try { ' +
      'foreach ($e in $zip.Entries) { ' +
        '$target = [System.IO.Path]::GetFullPath([System.IO.Path]::Combine($dest, $e.FullName)); ' +
        'if (-not $target.StartsWith($dest, [System.StringComparison]::OrdinalIgnoreCase)) { continue }; ' +
        'if ($e.FullName.EndsWith(''/'') -or $e.FullName.EndsWith(''\'') -or $e.Name -eq '''') { ' +
          '[System.IO.Directory]::CreateDirectory($target) | Out-Null; continue ' +
        '}; ' +
        '[System.IO.Directory]::CreateDirectory([System.IO.Path]::GetDirectoryName($target)) | Out-Null; ' +
        '[System.IO.Compression.ZipFileExtensions]::ExtractToFile($e, $target, $true); ' +
      '} ' +
    '} finally { $zip.Dispose() }"';
  if not Exec('powershell.exe', PsCmd, '', SW_SHOW, ewWaitUntilTerminated, ResultCode) or (ResultCode <> 0) then begin
    MsgBox('Warning: Extracting bundled libraries returned code ' + IntToStr(ResultCode) + '. You can finish library setup using Dependency Doctor.', mbError, MB_OK);
  end;
end;

procedure Extract7zArchive(const ArchivePath, DestDir: String);
var
  Exe7z, P, Params: String;
  ResultCode: Integer;
begin
  Exe7z := '';
  P := ExpandConstant('{app}\installer\7zr.exe');
  if FileExists(P) then Exe7z := P;
  if Exe7z = '' then begin
    P := ExpandConstant('{commonpf}\7-Zip\7z.exe');
    if FileExists(P) then Exe7z := P;
  end;
  if Exe7z = '' then begin
    P := ExpandConstant('{commonpf32}\7-Zip\7z.exe');
    if FileExists(P) then Exe7z := P;
  end;
  if Exe7z = '' then begin
    P := ExpandConstant('{localappdata}\Programs\7-Zip\7z.exe');
    if FileExists(P) then Exe7z := P;
  end;

  if Exe7z <> '' then begin
    Params := 'x "' + ArchivePath + '" -o"' + RemoveBackslash(DestDir) + '" -y';
    if not Exec(Exe7z, Params, '', SW_SHOW, ewWaitUntilTerminated, ResultCode) or (ResultCode <> 0) then
      MsgBox('Warning: 7-Zip extraction returned code ' + IntToStr(ResultCode) + '. You can finish library setup using Dependency Doctor.', mbError, MB_OK);
    Exit;
  end;

  { Fallback to Windows 11 built-in libarchive tar.exe }
  Params := '-xf "' + ArchivePath + '" -C "' + RemoveBackslash(DestDir) + '"';
  if not Exec('tar.exe', Params, '', SW_SHOW, ewWaitUntilTerminated, ResultCode) or (ResultCode <> 0) then
    MsgBox('Could not extract wxAppCreator-libs.7z (code ' + IntToStr(ResultCode) + '). Install 7-Zip or extract it manually into ' + DestDir + '.', mbError, MB_OK);
end;

procedure OnPostFilesInstalled;
var
  LibsRoot, Arch7zPath, ZipPath, CfgPath, PsScript, Params, AdminVal: String;
  ResultCode: Integer;
begin
  if PostSetupRan then Exit;
  PostSetupRan := True;

  LibsRoot := Trim(LibsDirPage.Values[0]);
  if (not LibsAlreadyPresent) and (LibsRoot <> '') then begin
    ForceDirectories(LibsRoot);
    Arch7zPath := ExpandConstant('{src}\wxAppCreator-libs.7z');
    ZipPath := ExpandConstant('{src}\wxAppCreator-libs.zip');
    if FileExists(Arch7zPath) then
      Extract7zArchive(Arch7zPath, LibsRoot)
    else if FileExists(ZipPath) then
      ExtractZipArchive(ZipPath, LibsRoot);
  end;

  CfgPath := ExpandConstant('{app}\wxAppCreator.cfg');
  if LibsRoot <> '' then
    WriteLibsRootToCfg(CfgPath, LibsRoot);

  if not EnvVarsAlreadySet then begin
    PsScript := ExpandConstant('{app}\installer\libs_env_wizard.ps1');
    if IsAdminInstallMode then AdminVal := '1' else AdminVal := '0';
    Params := '-NoProfile -ExecutionPolicy Bypass -STA -File "' + PsScript + '" -LibsRoot "' + LibsRoot + '" -IsAdmin ' + AdminVal + ' -AppDir "' + ExpandConstant('{app}') + '"';
    Exec('powershell.exe', Params, '', SW_SHOWNORMAL, ewWaitUntilTerminated, ResultCode);
  end;
end;

function RuntimeNeeded: Boolean;
var
  Key, Carried: String;
  Installed, Major, Minor, Bld: Cardinal;
  Have, Need: Int64;
begin
  if Is64BitInstallMode then begin Key := 'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64'; Carried := '{#RuntimeX64}'; end
  else begin Key := 'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x86'; Carried := '{#RuntimeX86}'; end;
  Result := True;
  if not RegQueryDWordValue(HKLM, Key, 'Installed', Installed) or (Installed <> 1) then Exit;
  if not (RegQueryDWordValue(HKLM, Key, 'Major', Major) and RegQueryDWordValue(HKLM, Key, 'Minor', Minor)
    and RegQueryDWordValue(HKLM, Key, 'Bld', Bld)) then Exit;
  Have := (Int64(Major) * 1000 + Minor) * 100000 + Bld;
  Need := StrToInt64Def(Copy(Carried, 1, Pos('.', Carried) - 1), 14) * 1000 * 100000;
  Delete(Carried, 1, Pos('.', Carried));
  Need := Need + StrToInt64Def(Copy(Carried, 1, Pos('.', Carried) - 1), 0) * 100000;
  Delete(Carried, 1, Pos('.', Carried));
  if Pos('.', Carried) > 0 then Carried := Copy(Carried, 1, Pos('.', Carried) - 1);
  Need := Need + StrToInt64Def(Carried, 0);
  Result := Have < Need;
end;

#ifndef NoPrevInstallCheck
  #include SharedKitDir + "\shared_install_wizard.iss"
#endif
