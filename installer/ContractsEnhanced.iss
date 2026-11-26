; Build through tools/package_release.py --iscc so the payload version and ABI are checked first.
#define Product "Contracts Enhanced"
#define SupportDir "Contracts Enhanced Support"

[Setup]
AppId={{7CF4AF4F-F052-4E34-B6D7-A397E6D98318}
AppName={#Product}
AppVersion={#AppVersion}
AppPublisher=Aquiles / Victor Baeza
AppPublisherURL=https://github.com/VictorG238
VersionInfoVersion={#AppVersion}
VersionInfoDescription=Contracts Enhanced installer
DefaultDirName={code:DefaultGameDir}
AppendDefaultDirName=no
DisableProgramGroupPage=yes
DirExistsWarning=no
PrivilegesRequired=lowest
UninstallFilesDir={app}\{#SupportDir}
UninstallDisplayName={#Product}
OutputBaseFilename=ContractsEnhanced-Setup-{#AppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
DisableWelcomePage=no
ShowLanguageDialog=auto
LanguageDetectionMethod=uilanguage

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"

[CustomMessages]
en.FixGroup=Fixes to test
en.FrameLimit=Frame rate limiter (monitor refresh rate with a new configuration)
en.Settings=In-game settings panel (F10)
en.Timer=Game clock fix (keeps game speed correct above 60 FPS)
en.Aspect=Experimental widescreen proportions (no 4:3 stretch)
en.NoGame=Choose the folder containing HitmanContracts.exe.
en.UnsupportedGame=This installer supports the Steam 1.0.0.175 executable (build 172034). The selected executable does not match that build.
en.ForeignProxy=This folder already contains a d3d8.dll from another setup. The installer has left it in place.
es.FixGroup=Correcciones para probar
es.FrameLimit=Límite de FPS (frecuencia del monitor con una configuración nueva)
es.Settings=Panel de configuración dentro del juego (F10)
es.Timer=Corrección del reloj del juego (mantiene la velocidad correcta por encima de 60 FPS)
es.Aspect=Proporciones panorámicas experimentales (sin estirar el 4:3)
es.NoGame=Selecciona la carpeta que contiene HitmanContracts.exe.
es.UnsupportedGame=Este instalador admite el ejecutable de Steam 1.0.0.175 (build 172034). El ejecutable seleccionado no coincide con esa versión.
es.ForeignProxy=Esta carpeta ya contiene un d3d8.dll de otra instalación. El instalador lo ha dejado intacto.

[Tasks]
Name: "framelimit"; Description: "{cm:FrameLimit}"; GroupDescription: "{cm:FixGroup}"
Name: "settings"; Description: "{cm:Settings}"; GroupDescription: "{cm:FixGroup}"
Name: "timer"; Description: "{cm:Timer}"; GroupDescription: "{cm:FixGroup}"
Name: "aspect"; Description: "{cm:Aspect}"; GroupDescription: "{cm:FixGroup}"; Flags: unchecked

[Files]
Source: "{#ProxyDll}"; DestDir: "{app}"; DestName: "d3d8.dll"; Flags: ignoreversion
Source: "..\contracts-enhanced.ini"; DestDir: "{app}"; Flags: onlyifdoesntexist uninsneveruninstall
Source: "..\docs\INSTALL.md"; DestDir: "{app}\{#SupportDir}"; Flags: ignoreversion
Source: "..\CHANGELOG.md"; DestDir: "{app}\{#SupportDir}"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}\{#SupportDir}"; Flags: ignoreversion

[INI]
Filename: "{app}\contracts-enhanced.ini"; Section: "framelimit"; Key: "Enabled"; String: "1"; Tasks: framelimit
Filename: "{app}\contracts-enhanced.ini"; Section: "framelimit"; Key: "Enabled"; String: "0"; Tasks: not framelimit
Filename: "{app}\contracts-enhanced.ini"; Section: "settings"; Key: "Enabled"; String: "1"; Tasks: settings
Filename: "{app}\contracts-enhanced.ini"; Section: "settings"; Key: "Enabled"; String: "0"; Tasks: not settings
Filename: "{app}\contracts-enhanced.ini"; Section: "timer"; Key: "Enabled"; String: "1"; Tasks: timer
Filename: "{app}\contracts-enhanced.ini"; Section: "timer"; Key: "Enabled"; String: "0"; Tasks: not timer
Filename: "{app}\contracts-enhanced.ini"; Section: "aspect"; Key: "Enabled"; String: "1"; Tasks: aspect
Filename: "{app}\contracts-enhanced.ini"; Section: "aspect"; Key: "Enabled"; String: "0"; Tasks: not aspect
[Code]
const
  GameExe = 'HitmanContracts.exe';
  GameHash = '189f8ce2e40603db1387266e960fcf102c479ad4de83d31b1cbfe3647b6cd702';
  SteamAppKey = 'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Steam App 247430';
  SteamGamePath = 'steamapps\common\Hitman Contracts';

function IsGameDir(const Dir: String): Boolean;
begin
  Result := (Dir <> '') and FileExists(AddBackslash(Dir) + GameExe);
end;

function DefaultGameDir(Param: String): String;
var
  Dir, Steam: String;
begin
  if (RegQueryStringValue(HKLM32, SteamAppKey, 'InstallLocation', Dir) and IsGameDir(Dir)) or
    (IsWin64 and RegQueryStringValue(HKLM64, SteamAppKey, 'InstallLocation', Dir) and IsGameDir(Dir)) then
    Result := Dir
  else begin
    if RegQueryStringValue(HKLM32, 'SOFTWARE\Valve\Steam', 'InstallPath', Steam) or
      RegQueryStringValue(HKCU, 'Software\Valve\Steam', 'SteamPath', Steam) then begin
      StringChangeEx(Steam, '/', '\', True);
      Dir := AddBackslash(Steam) + SteamGamePath;
      if IsGameDir(Dir) then begin
        Result := Dir;
        exit;
      end;
    end;
    Result := ExpandConstant('{commonpf32}\Steam\') + SteamGamePath;
  end;
end;

function HasForeignProxy(const Dir: String): Boolean;
var
  Path: String;
  Data: AnsiString;
begin
  Path := AddBackslash(Dir) + 'd3d8.dll';
  Result := DirExists(Path) or (FileExists(Path) and
    (not LoadStringFromFile(Path, Data) or (Pos('Contracts Enhanced ', Data) = 0)));
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Dir: String;
begin
  Result := '';
  Dir := WizardDirValue;
  if not IsGameDir(Dir) then
    Result := CustomMessage('NoGame')
  else if HasForeignProxy(Dir) then
    Result := CustomMessage('ForeignProxy')
  else if CompareText(GetSHA256OfFile(AddBackslash(Dir) + GameExe), GameHash) <> 0 then
    Result := CustomMessage('UnsupportedGame');
end;

function InitializeUninstall: Boolean;
begin
  Result := not HasForeignProxy(ExpandConstant('{app}'));
  if not Result then
    SuppressibleMsgBox(CustomMessage('ForeignProxy'), mbError, MB_OK, IDOK);
end;
