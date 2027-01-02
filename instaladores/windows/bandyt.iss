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
; El resto de lo que abre: también aparece en «Abrir con».
Root: HKCU; Subkey: "Software\Classes\BandytArchivo"; ValueType: string; ValueData: "Archivo de Bandyt"; Flags: uninsdeletekey
Root: HKCU; Subkey: "Software\Classes\BandytArchivo\DefaultIcon"; ValueType: string; ValueData: "{app}\Bandyt.exe,0"
Root: HKCU; Subkey: "Software\Classes\BandytArchivo\shell\open\command"; ValueType: string; ValueData: """{app}\Bandyt.exe"" ""%1"""
Root: HKCU; Subkey: "Software\Classes\BandytCorreo"; ValueType: string; ValueData: "Mensaje de correo"; Flags: uninsdeletekey
Root: HKCU; Subkey: "Software\Classes\BandytCorreo"; ValueType: string; ValueName: "URL Protocol"; ValueData: ""
Root: HKCU; Subkey: "Software\Classes\BandytCorreo\DefaultIcon"; ValueType: string; ValueData: "{app}\Bandyt.exe,0"
Root: HKCU; Subkey: "Software\Classes\BandytCorreo\shell\open\command"; ValueType: string; ValueData: """{app}\Bandyt.exe"" ""%1"""
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\Capabilities\URLAssociations"; ValueType: string; ValueName: "mailto"; ValueData: "BandytCorreo"
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\Capabilities\FileAssociations"; ValueType: string; ValueName: ".shtml"; ValueData: "BandytHTML"
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\Capabilities\FileAssociations"; ValueType: string; ValueName: ".xht"; ValueData: "BandytHTML"
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\Capabilities\FileAssociations"; ValueType: string; ValueName: ".xhtml"; ValueData: "BandytHTML"
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\Capabilities\FileAssociations"; ValueType: string; ValueName: ".pdf"; ValueData: "BandytArchivo"
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\Capabilities\FileAssociations"; ValueType: string; ValueName: ".svg"; ValueData: "BandytArchivo"
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\Capabilities\FileAssociations"; ValueType: string; ValueName: ".webp"; ValueData: "BandytArchivo"
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\Capabilities\FileAssociations"; ValueType: string; ValueName: ".avif"; ValueData: "BandytArchivo"
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\Capabilities\FileAssociations"; ValueType: string; ValueName: ".png"; ValueData: "BandytArchivo"
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\Capabilities\FileAssociations"; ValueType: string; ValueName: ".jpg"; ValueData: "BandytArchivo"
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\Capabilities\FileAssociations"; ValueType: string; ValueName: ".jpeg"; ValueData: "BandytArchivo"
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\Capabilities\FileAssociations"; ValueType: string; ValueName: ".gif"; ValueData: "BandytArchivo"
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\Capabilities\FileAssociations"; ValueType: string; ValueName: ".webm"; ValueData: "BandytArchivo"
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\Capabilities\FileAssociations"; ValueType: string; ValueName: ".ogg"; ValueData: "BandytArchivo"
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\Capabilities\FileAssociations"; ValueType: string; ValueName: ".ogv"; ValueData: "BandytArchivo"
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\Capabilities\FileAssociations"; ValueType: string; ValueName: ".oga"; ValueData: "BandytArchivo"
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\Capabilities\FileAssociations"; ValueType: string; ValueName: ".flac"; ValueData: "BandytArchivo"
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\Capabilities\FileAssociations"; ValueType: string; ValueName: ".mht"; ValueData: "BandytArchivo"
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\Capabilities\FileAssociations"; ValueType: string; ValueName: ".mhtml"; ValueData: "BandytArchivo"
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\Capabilities\FileAssociations"; ValueType: string; ValueName: ".xml"; ValueData: "BandytArchivo"
Root: HKCU; Subkey: "Software\Clients\StartMenuInternet\Bandyt\Capabilities\FileAssociations"; ValueType: string; ValueName: ".json"; ValueData: "BandytArchivo"
Root: HKCU; Subkey: "Software\Classes\.html\OpenWithProgids"; ValueType: string; ValueName: "BandytHTML"; ValueData: ""; Flags: uninsdeletevalue
Root: HKCU; Subkey: "Software\Classes\.htm\OpenWithProgids"; ValueType: string; ValueName: "BandytHTML"; ValueData: ""; Flags: uninsdeletevalue
Root: HKCU; Subkey: "Software\Classes\.shtml\OpenWithProgids"; ValueType: string; ValueName: "BandytHTML"; ValueData: ""; Flags: uninsdeletevalue
Root: HKCU; Subkey: "Software\Classes\.xht\OpenWithProgids"; ValueType: string; ValueName: "BandytHTML"; ValueData: ""; Flags: uninsdeletevalue
Root: HKCU; Subkey: "Software\Classes\.xhtml\OpenWithProgids"; ValueType: string; ValueName: "BandytHTML"; ValueData: ""; Flags: uninsdeletevalue
Root: HKCU; Subkey: "Software\Classes\.pdf\OpenWithProgids"; ValueType: string; ValueName: "BandytArchivo"; ValueData: ""; Flags: uninsdeletevalue
Root: HKCU; Subkey: "Software\Classes\.svg\OpenWithProgids"; ValueType: string; ValueName: "BandytArchivo"; ValueData: ""; Flags: uninsdeletevalue
Root: HKCU; Subkey: "Software\Classes\.webp\OpenWithProgids"; ValueType: string; ValueName: "BandytArchivo"; ValueData: ""; Flags: uninsdeletevalue
Root: HKCU; Subkey: "Software\Classes\.avif\OpenWithProgids"; ValueType: string; ValueName: "BandytArchivo"; ValueData: ""; Flags: uninsdeletevalue
Root: HKCU; Subkey: "Software\Classes\.png\OpenWithProgids"; ValueType: string; ValueName: "BandytArchivo"; ValueData: ""; Flags: uninsdeletevalue
Root: HKCU; Subkey: "Software\Classes\.jpg\OpenWithProgids"; ValueType: string; ValueName: "BandytArchivo"; ValueData: ""; Flags: uninsdeletevalue
Root: HKCU; Subkey: "Software\Classes\.jpeg\OpenWithProgids"; ValueType: string; ValueName: "BandytArchivo"; ValueData: ""; Flags: uninsdeletevalue
Root: HKCU; Subkey: "Software\Classes\.gif\OpenWithProgids"; ValueType: string; ValueName: "BandytArchivo"; ValueData: ""; Flags: uninsdeletevalue
Root: HKCU; Subkey: "Software\Classes\.webm\OpenWithProgids"; ValueType: string; ValueName: "BandytArchivo"; ValueData: ""; Flags: uninsdeletevalue
Root: HKCU; Subkey: "Software\Classes\.ogg\OpenWithProgids"; ValueType: string; ValueName: "BandytArchivo"; ValueData: ""; Flags: uninsdeletevalue
Root: HKCU; Subkey: "Software\Classes\.ogv\OpenWithProgids"; ValueType: string; ValueName: "BandytArchivo"; ValueData: ""; Flags: uninsdeletevalue
Root: HKCU; Subkey: "Software\Classes\.oga\OpenWithProgids"; ValueType: string; ValueName: "BandytArchivo"; ValueData: ""; Flags: uninsdeletevalue
Root: HKCU; Subkey: "Software\Classes\.flac\OpenWithProgids"; ValueType: string; ValueName: "BandytArchivo"; ValueData: ""; Flags: uninsdeletevalue
Root: HKCU; Subkey: "Software\Classes\.mht\OpenWithProgids"; ValueType: string; ValueName: "BandytArchivo"; ValueData: ""; Flags: uninsdeletevalue
Root: HKCU; Subkey: "Software\Classes\.mhtml\OpenWithProgids"; ValueType: string; ValueName: "BandytArchivo"; ValueData: ""; Flags: uninsdeletevalue
Root: HKCU; Subkey: "Software\Classes\.xml\OpenWithProgids"; ValueType: string; ValueName: "BandytArchivo"; ValueData: ""; Flags: uninsdeletevalue
Root: HKCU; Subkey: "Software\Classes\.json\OpenWithProgids"; ValueType: string; ValueName: "BandytArchivo"; ValueData: ""; Flags: uninsdeletevalue
Root: HKCU; Subkey: "Software\RegisteredApplications"; ValueType: string; ValueName: "Bandyt"; ValueData: "Software\Clients\StartMenuInternet\Bandyt\Capabilities"; Flags: uninsdeletevalue

[Run]
Filename: "{app}\Bandyt.exe"; Description: "Abrir Bandyt"; Flags: nowait postinstall skipifsilent
Filename: "{app}\Bandyt.exe"; Flags: nowait; Check: Reabrir

[Code]
function Reabrir: Boolean;
begin
  Result := ExpandConstant('{param:ABRIR|0}') = '1';
end;
