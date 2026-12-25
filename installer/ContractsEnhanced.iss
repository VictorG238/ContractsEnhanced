; Contracts Enhanced - Windows installer (Inno Setup 6). Saved as UTF-8 with BOM (translated texts).
;
; Build after the Release build, so the payload version and ABI are checked first:
;   python -I tools/package_release.py --iscc "<path to ISCC.exe>"
; which runs: iscc /DAppVersion=<version> /DProxyDll=<build\Release\d3d8.dll> /O<dist> installer\ContractsEnhanced.iss
; Output: dist\ContractsEnhanced-Setup-<version>.exe
;
; What it does: finds the Steam install of Hitman: Contracts (or lets the player choose the folder that contains
; HitmanContracts.exe), copies d3d8.dll + contracts-enhanced.ini next to the game and registers an uninstaller. It never
; touches the game's own files. It refuses to overwrite a d3d8.dll that belongs to another mod, and keeps an existing
; contracts-enhanced.ini (the player's configuration) on update.

#if VER < EncodeVer(6, 6, 0)
  #error Inno Setup 6.6 or newer is required (dark wizard style)
#endif
#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef ProxyDll
  #define ProxyDll "..\build\Release\d3d8.dll"
#endif
; Subfolder of the game folder for the uninstaller and docs. Kept from 0.2/0.3 so updates reuse it. Must not be
; "Contracts Enhanced": that is the usual name of a development checkout inside the game folder.
#define SubDir "Contracts Enhanced Support"
#define Author "Aquiles / Victor Baeza"
#define AuthorUrl "https://github.com/VictorG238"
#define RepoUrl "https://github.com/VictorG238/ContractsEnhanced"
#define RepoUrlShort "github.com/VictorG238/ContractsEnhanced"

[Setup]
; Same AppId as the 0.2/0.3 installers, so this one updates them in place.
AppId={{7CF4AF4F-F052-4E34-B6D7-A397E6D98318}
AppName=Contracts Enhanced
AppVersion={#AppVersion}
AppVerName=Contracts Enhanced {#AppVersion}
AppPublisher={#Author}
AppPublisherURL={#AuthorUrl}
AppSupportURL={#RepoUrl}/issues
AppUpdatesURL={#RepoUrl}/releases
AppCopyright=Copyright (c) 2026 {#Author} - MIT License
AppComments=Unofficial fixes for Hitman: Contracts (Steam)
VersionInfoVersion={#AppVersion}
VersionInfoCompany={#Author}
VersionInfoDescription=Contracts Enhanced installer
DefaultDirName={code:DefaultGameDir}
AppendDefaultDirName=no
DirExistsWarning=no
UsePreviousAppDir=yes
; Always show the game folder page, also on update (the default "auto" skips it when a previous install is found).
DisableDirPage=no
DisableProgramGroupPage=yes
; Uninstaller and docs go into a subfolder, so only d3d8.dll and contracts-enhanced.ini sit next to the game.
UninstallFilesDir={app}\{#SubDir}
UninstallDisplayName=Contracts Enhanced
; No elevation: Steam libraries are writable by the user. A non-writable folder is reported on the folder page.
PrivilegesRequired=lowest
OutputBaseFilename=ContractsEnhanced-Setup-{#AppVersion}
Compression=lzma2
SolidCompression=yes
; Dark wizard (Inno Setup 6.6+), matching the night-blue artwork.
WizardStyle=modern dark
SetupLogging=yes
; Branded welcome page (artwork from installer/make_art.ps1: plain shapes and text, no game assets), one image per DPI
; scale (100-200 %); the closest is stretched to fill the panel.
DisableWelcomePage=no
WizardImageFile=art\wizard-164x314.bmp,art\wizard-192x386.bmp,art\wizard-246x459.bmp,art\wizard-273x556.bmp,art\wizard-328x628.bmp
WizardSmallImageFile=art\small-55x55.bmp,art\small-64x68.bmp,art\small-83x80.bmp,art\small-92x97.bmp,art\small-110x106.bmp
WizardImageStretch=yes
WizardImageBackColor=#0c0f15

; Suggest the Windows UI language and allow a different choice.
ShowLanguageDialog=yes
LanguageDetectionMethod=uilanguage

[Languages]
; InfoBefore page: what gets fixed, how, which files are added, how to uninstall (transparency).
; ChineseSimplified/ChineseTraditional/Hindi come from the Inno Setup translations repository (installer/languages/).
Name: "en"; MessagesFile: "compiler:Default.isl"; InfoBeforeFile: "info-en.txt"
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"; InfoBeforeFile: "info-es.txt"
Name: "pt"; MessagesFile: "compiler:Languages\Portuguese.isl"; InfoBeforeFile: "info-pt.txt"
Name: "ptbr"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"; InfoBeforeFile: "info-ptbr.txt"
Name: "de"; MessagesFile: "compiler:Languages\German.isl"; InfoBeforeFile: "info-de.txt"
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"; InfoBeforeFile: "info-fr.txt"
Name: "it"; MessagesFile: "compiler:Languages\Italian.isl"; InfoBeforeFile: "info-it.txt"
Name: "ru"; MessagesFile: "compiler:Languages\Russian.isl"; InfoBeforeFile: "info-ru.txt"
Name: "pl"; MessagesFile: "compiler:Languages\Polish.isl"; InfoBeforeFile: "info-pl.txt"
Name: "ar"; MessagesFile: "compiler:Languages\Arabic.isl"; InfoBeforeFile: "info-ar.txt"
Name: "ja"; MessagesFile: "compiler:Languages\Japanese.isl"; InfoBeforeFile: "info-ja.txt"
#if FileExists(AddBackslash(SourcePath) + "languages\ChineseSimplified.isl")
  #define HaveZhCn
Name: "zhcn"; MessagesFile: "languages\ChineseSimplified.isl"; InfoBeforeFile: "info-zhcn.txt"
#endif
#if FileExists(AddBackslash(SourcePath) + "languages\ChineseTraditional.isl")
  #define HaveZhTw
Name: "zhtw"; MessagesFile: "languages\ChineseTraditional.isl"; InfoBeforeFile: "info-zhtw.txt"
#endif
#if FileExists(AddBackslash(SourcePath) + "languages\Hindi.islu")
  #define HaveHi
Name: "hi"; MessagesFile: "languages\Hindi.islu"; InfoBeforeFile: "info-hi.txt"
#endif

[Tasks]
Name: "settings"; Description: "{cm:TaskSettings}"; GroupDescription: "{cm:GroupFixes}"
Name: "framelimit"; Description: "{cm:TaskFrameLimit}"; GroupDescription: "{cm:GroupFixes}"
Name: "timer"; Description: "{cm:TaskTimer}"; GroupDescription: "{cm:GroupFixes}"
Name: "visuals"; Description: "{cm:TaskVisuals}"; GroupDescription: "{cm:GroupFixes}"
Name: "aspect"; Description: "{cm:TaskAspect}"; GroupDescription: "{cm:GroupFixes}"; Flags: unchecked

; Texts of each language (custom messages + the standard messages we override).
#include "lang\en.iss"
#include "lang\es.iss"
#include "lang\pt.iss"
#include "lang\ptbr.iss"
#include "lang\de.iss"
#include "lang\fr.iss"
#include "lang\it.iss"
#include "lang\ru.iss"
#include "lang\pl.iss"
#include "lang\ar.iss"
#include "lang\ja.iss"
#ifdef HaveZhCn
  #include "lang\zhcn.iss"
#endif
#ifdef HaveZhTw
  #include "lang\zhtw.iss"
#endif
#ifdef HaveHi
  #include "lang\hi.iss"
#endif

[Files]
Source: "{#ProxyDll}"; DestDir: "{app}"; DestName: "d3d8.dll"; Flags: ignoreversion
; Keep the player's configuration on update.
Source: "..\contracts-enhanced.ini"; DestDir: "{app}"; Flags: onlyifdoesntexist
Source: "..\docs\INSTALL.md"; DestDir: "{app}\{#SubDir}"; Flags: ignoreversion
Source: "..\CHANGELOG.md"; DestDir: "{app}\{#SubDir}"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}\{#SubDir}"; DestName: "LICENSE.txt"; Flags: ignoreversion

[InstallDelete]
; 0.2/0.3 installed the license without an extension.
Type: files; Name: "{app}\{#SubDir}\LICENSE"

[UninstallDelete]
; Files the proxy writes while the game runs.
Type: files; Name: "{app}\contracts-enhanced.ini"
Type: files; Name: "{app}\contracts-enhanced.log"
Type: dirifempty; Name: "{app}\{#SubDir}"

[Code]
const
  GameExe = 'HitmanContracts.exe';
  // HitmanContracts.exe build the engine fixes were made for (src/common/game_build.cpp): Steam 1.0.0.175.
  KnownExeSha256 = '189f8ce2e40603db1387266e960fcf102c479ad4de83d31b1cbfe3647b6cd702';
  SteamAppKey = 'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Steam App 247430';
  SteamGamePath = 'steamapps\common\Hitman Contracts';
  ProxyMarker = 'Contracts Enhanced ';
  // Sections of contracts-enhanced.ini that the "visuals" task turns on together.
  VisualFixes = 'twosided,scroll,menulight,smoke,textures,glow,splash,indoorrain,shadows,reticle';

function IsGameDir(const Dir: String): Boolean;
begin
  Result := (Dir <> '') and FileExists(AddBackslash(Dir) + GameExe);
end;

// Steam registers every installed game under "Steam App <id>"; otherwise try the default library.
function DefaultGameDir(Param: String): String;
var
  Dir, Steam: String;
begin
  Result := '';
  if RegQueryStringValue(HKLM32, SteamAppKey, 'InstallLocation', Dir) and IsGameDir(Dir) then
    Result := Dir
  else if IsWin64 and RegQueryStringValue(HKLM64, SteamAppKey, 'InstallLocation', Dir) and IsGameDir(Dir) then
    Result := Dir
  else begin
    Dir := '';
    Steam := '';
    if not RegQueryStringValue(HKLM32, 'SOFTWARE\Valve\Steam', 'InstallPath', Steam) then
      if RegQueryStringValue(HKCU, 'Software\Valve\Steam', 'SteamPath', Steam) then
        StringChangeEx(Steam, '/', '\', True);
    if Steam <> '' then
      Dir := AddBackslash(Steam) + SteamGamePath;
    if IsGameDir(Dir) then
      Result := Dir;
  end;
  if Result = '' then
    Result := ExpandConstant('{commonpf32}\Steam\') + SteamGamePath;
end;

// A d3d8.dll of ours contains the version string "Contracts Enhanced x.y.z".
function IsOurProxy(const FileName: String): Boolean;
var
  Data: AnsiString;
begin
  Result := LoadStringFromFile(FileName, Data) and (Pos(ProxyMarker, Data) > 0);
end;

function HasForeignProxy(const Dir: String): Boolean;
var
  Path: String;
begin
  Path := AddBackslash(Dir) + 'd3d8.dll';
  Result := DirExists(Path) or (FileExists(Path) and not IsOurProxy(Path));
end;

// The installer runs without administrator rights: check that the game folder accepts new files.
function IsWritableDir(const Dir: String): Boolean;
var
  Probe: String;
begin
  Probe := Dir + 'contracts-enhanced-write-test.tmp';
  Result := SaveStringToFile(Probe, 'x', False);
  if Result then
    DeleteFile(Probe);
end;

function NextButtonClick(CurPageID: Integer): Boolean;
var
  Dir: String;
begin
  Result := True;
  if CurPageID <> wpSelectDir then
    exit;
  Dir := AddBackslash(WizardDirValue);
  if not IsGameDir(Dir) then begin
    MsgBox(CustomMessage('NoGame'), mbError, MB_OK);
    Result := False;
    exit;
  end;
  if HasForeignProxy(Dir) then begin
    MsgBox(CustomMessage('ForeignDll'), mbError, MB_OK);
    Result := False;
    exit;
  end;
  if not IsWritableDir(Dir) then begin
    MsgBox(CustomMessage('NotWritable'), mbError, MB_OK);
    Result := False;
    exit;
  end;
  if CompareText(GetSHA256OfFile(Dir + GameExe), KnownExeSha256) <> 0 then
    Result := MsgBox(CustomMessage('UnknownExe'), mbConfirmation, MB_YESNO) = IDYES;
end;

// Never remove a d3d8.dll that another mod put in place after this one was installed.
function InitializeUninstall: Boolean;
begin
  Result := not HasForeignProxy(ExpandConstant('{app}'));
  if not Result then
    SuppressibleMsgBox(CustomMessage('ForeignDll'), mbError, MB_OK, IDOK);
end;

function SetForegroundWindow(Wnd: HWND): BOOL; external 'SetForegroundWindow@user32.dll stdcall';

procedure RepoLinkClick(Sender: TObject);
var
  Code: Integer;
begin
  ShellExecAsOriginalUser('open', '{#RepoUrl}', '', '', SW_SHOWNORMAL, ewNoWait, Code);
end;

// Link to the project page at the bottom left of every wizard page.
procedure InitializeWizard;
var
  Link: TNewStaticText;
begin
  Link := TNewStaticText.Create(WizardForm);
  Link.Parent := WizardForm;
  Link.Caption := '{#RepoUrlShort}';
  Link.Hint := CustomMessage('ProjectPage') + ' {#RepoUrl}';
  Link.ShowHint := True;
  Link.Cursor := crHand;
  Link.Font.Color := clHotLight;
  Link.Font.Style := [fsUnderline];
  Link.OnClick := @RepoLinkClick;
  Link.Left := ScaleX(16);
  Link.Top := WizardForm.CancelButton.Top + (WizardForm.CancelButton.Height - Link.Height) div 2;
end;

// The first page brings the window to the front (it could open behind other windows).
var
  BroughtToFront: Boolean;

procedure CurPageChanged(CurPageID: Integer);
begin
  if not BroughtToFront then begin
    BroughtToFront := True;
    BringToFrontAndRestore;
    SetForegroundWindow(WizardForm.Handle);
  end;
end;

// contracts-enhanced.ini: [<fix>] Enabled follows the task choices (also on update, where the rest is kept).
procedure SetFix(const Fix: String);
var
  Value: String;
begin
  if WizardIsTaskSelected(Fix) then
    Value := '1'
  else
    Value := '0';
  SetIniString(Fix, 'Enabled', Value, ExpandConstant('{app}\contracts-enhanced.ini'));
end;

// One choice for all visual fixes. If the file already has some of them on, the player's own choices stay as they are
// and only the fixes that the file does not know yet are turned on.
procedure SetVisualFixes;
var
  Ini: String;
  Fixes: TArrayOfString;
  I: Integer;
  Chosen: Boolean;
begin
  Ini := ExpandConstant('{app}\contracts-enhanced.ini');
  Fixes := StringSplit(VisualFixes, [','], stAll);
  Chosen := False;
  for I := 0 to GetArrayLength(Fixes) - 1 do
    if GetIniString(Fixes[I], 'Enabled', '', Ini) = '1' then
      Chosen := True;
  for I := 0 to GetArrayLength(Fixes) - 1 do
    if not WizardIsTaskSelected('visuals') then
      SetIniString(Fixes[I], 'Enabled', '0', Ini)
    else if not Chosen or (GetIniString(Fixes[I], 'Enabled', '', Ini) = '') then
      SetIniString(Fixes[I], 'Enabled', '1', Ini);
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then begin
    SetFix('settings');
    SetFix('framelimit');
    SetFix('timer');
    SetFix('aspect');
    SetVisualFixes;
  end;
end;
