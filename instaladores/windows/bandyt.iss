; Instalador de Bandyt. Para el usuario actual, sin permisos de administrador.
;   iscc /DVersion=1.9.0 /DCarpeta=C:\ruta\a\los\archivos bandyt.iss
[Setup]
AppId={{6E0B5B0E-3C5D-4B0A-9C0B-7B1E5D2F8A41}
AppName=Bandyt
AppVersion={#Version}
AppPublisher=Enzo-sh
AppPublisherURL=https://github.com/Enzo-sh/Bandyt
DefaultDirName={localappdata}\Programs\Bandyt
PrivilegesRequired=lowest
DisableProgramGroupPage=yes
DisableDirPage=yes
DisableReadyPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
SetupIconFile=bandyt.ico
UninstallDisplayIcon={app}\Bandyt.exe
UninstallDisplayName=Bandyt
CloseApplications=force
RestartApplications=no
ChangesAssociations=yes
OutputBaseFilename=Bandyt-windows
VersionInfoVersion={#Version}

[Languages]
Name: es; MessagesFile: compiler:Languages\Spanish.isl

[Tasks]
Name: escritorio; Description: "Crear un acceso directo en el escritorio"

[InstallDelete]
; Lo que una versión nueva ya no trae no tiene que quedar mezclado.
Type: filesandordirs; Name: "{app}\qml"
Type: filesandordirs; Name: "{app}\quickzap"
Type: filesandordirs; Name: "{app}\python"

[Files]
Source: "{#Carpeta}\*"; DestDir: "{app}"; Flags: recursesubdirs ignoreversion

[Icons]
Name: "{autoprograms}\Bandyt"; Filename: "{app}\Bandyt.exe"
Name: "{autodesktop}\Bandyt"; Filename: "{app}\Bandyt.exe"; Tasks: escritorio

[Registry]
; Para que figure entre los navegadores en Configuración, Aplicaciones predeterminadas.
Root: HKCU; Subkey: "Software\Classes\BandytHTML"; ValueType: string; ValueData: "Página web"; Flags: uninsdeletekey
Root: HKCU; Subkey: "Software\Classes\BandytHTML\DefaultIcon"; ValueType: string; ValueData: "{app}\Bandyt.exe,0"
Root: HKCU; Subkey: "Software\Classes\BandytHTML\shell\open\command"; ValueType: string; ValueData: """{app}\Bandyt.exe"" ""%1"""
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt"; ValueType: string; ValueData: "Bandyt"; Flags: uninsdeletekey
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\DefaultIcon"; ValueType: string; ValueData: "{app}\Bandyt.exe,0"
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\shell\open\command"; ValueType: string; ValueData: """{app}\Bandyt.exe"""
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\Capabilities"; ValueType: string; ValueName: "ApplicationName"; ValueData: "Bandyt"
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\Capabilities"; ValueType: string; ValueName: "ApplicationDescription"; ValueData: "Navegador web"
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\Capabilities"; ValueType: string; ValueName: "ApplicationIcon"; ValueData: "{app}\Bandyt.exe,0"
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\Capabilities\URLAssociations"; ValueType: string; ValueName: "http"; ValueData: "BandytHTML"
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\Capabilities\URLAssociations"; ValueType: string; ValueName: "https"; ValueData: "BandytHTML"
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\Capabilities\FileAssociations"; ValueType: string; ValueName: ".html"; ValueData: "BandytHTML"
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\Capabilities\FileAssociations"; ValueType: string; ValueName: ".htm"; ValueData: "BandytHTML"
Root: HKCU; Subkey: "Software\RegisteredApplications"; ValueType: string; ValueName: "Bandyt"; ValueData: "Software\Clients\StartMenuInternet\Bandyt\Capabilities"; Flags: uninsdeletevalue

[Run]
Filename: "{app}\Bandyt.exe"; Description: "Abrir Bandyt"; Flags: nowait postinstall skipifsilent
Filename: "{app}\Bandyt.exe"; Flags: nowait; Check: Reabrir

[Code]
function Reabrir: Boolean;
begin
  Result := ExpandConstant('{param:ABRIR|0}') = '1';
end;
