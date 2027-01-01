# Compila Bandyt para Windows, corre las pruebas y arma el instalador. Lo usa .github/workflows/windows.yml;
# también sirve en una PC con Visual Studio 2022 (o Build Tools), Python 3, CMake, Ninja, OpenSSL e Inno Setup 6.
#   .\armar.ps1 -Salida C:\salida
param([string]$Salida = "$PWD\salida", [string]$Qt = '6.12.1', [string]$Motor = '6.140.1')
$ErrorActionPreference = 'Stop'
$raiz = (Resolve-Path "$PSScriptRoot\..\..").Path
function Paso($t) { Write-Host "`n=== $t" -ForegroundColor Cyan }
function Ver($t) { if ($LASTEXITCODE -ne 0) { throw "$t (código $LASTEXITCODE)" } }
$taller = Join-Path $env:TEMP 'bandyt-taller'
New-Item -ItemType Directory -Force $taller, $Salida | Out-Null

Paso 'Qt y su motor web'
$qtdir = Join-Path $taller "$Qt\msvc2022_64"
if (-not (Test-Path "$qtdir\bin\Qt6WebEngineCore.dll")) {
    # La 3.3.0 no encuentra Qt 6.11 o posterior en Windows; esta revisión sí (aqtinstall#1000).
    python -m pip install -q --disable-pip-version-check 'git+https://github.com/miurahr/aqtinstall@076e1659'; Ver 'pip'
    python -m aqt install-qt windows desktop $Qt win64_msvc2022_64 -m qtwebchannel qtpositioning -O $taller; Ver 'No se pudo descargar Qt'
    # Desde Qt 6.12 el motor web se publica aparte, con su propio número.
    $q = $Qt -replace '\.', ''; $m = $Motor -replace '\.', ''
    $id = "extensions.qtwebengine.$q.$m.win64_msvc2022_64"
    $sitio = "https://download.qt.io/online/qtsdkrepository/windows_x86/extensions/qtwebengine/$q/$m/msvc2022_64"
    $ficha = ([xml](Invoke-WebRequest "$sitio/Updates.xml").Content).Updates.PackageUpdate | Where-Object Name -eq $id
    $nombre = ($ficha.DownloadableArchives -split ',\s*') | Where-Object { $_ -like 'qtwebengine-*' }
    $url = "$sitio/$id/$($ficha.Version)$nombre"
    Invoke-WebRequest $url -OutFile "$taller\motor.7z"
    $suma = ([Text.Encoding]::ASCII.GetString((Invoke-WebRequest "$url.sha1").Content)).Trim().Split()[0]
    if ((Get-FileHash "$taller\motor.7z" -Algorithm SHA1).Hash -ne $suma) { throw 'El motor descargado no coincide con su suma' }
    7z x "$taller\motor.7z" "-o$qtdir" -y | Select-Object -Last 4; Ver '7z'
    if (-not (Test-Path "$qtdir\bin\Qt6WebEngineCore.dll")) { Get-ChildItem $taller -Depth 2 | Select-Object FullName; throw 'El motor quedó en otra carpeta' }
}

Paso 'Compilar'
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'Falta el compilador de Visual Studio' }
cmd /c "`"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul && set" | ForEach-Object { if ($_ -match '^([^=]+)=(.*)$') { Set-Item "env:$($matches[1])" $matches[2] } }
$ssl = if ($env:OPENSSL_ROOT_DIR) { $env:OPENSSL_ROOT_DIR } else { 'C:\Program Files\OpenSSL' }
$obra = Join-Path $taller 'obra'
cmake -S $raiz -B $obra -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$qtdir" "-DOPENSSL_ROOT_DIR=$ssl"; Ver 'Falló la configuración'
cmake --build $obra; Ver 'Falló la compilación'

Paso 'Pruebas unitarias'
$env:PATH = "$qtdir\bin;$ssl\bin;$env:PATH"
$env:QT_QPA_PLATFORM = 'offscreen'
& "$obra\bandyt_tests.exe" -o "$Salida\unitarias.txt,txt"
$fallo = $LASTEXITCODE
Get-Content "$Salida\unitarias.txt" -Encoding utf8 | Where-Object { $_ -notmatch '^PASS' }
Remove-Item Env:QT_QPA_PLATFORM
if ($fallo) { throw "Fallaron $fallo pruebas unitarias" }

Paso 'Reunir los archivos'
$app = Join-Path $taller 'app'
if (Test-Path $app) { Remove-Item -Recurse -Force $app }
New-Item -ItemType Directory $app | Out-Null
Copy-Item "$obra\Bandyt.exe" $app
& "$qtdir\bin\windeployqt.exe" --release --no-translations --no-compiler-runtime --skip-plugin-types qmltooling --qmldir "$raiz\ui" "$app\Bandyt.exe"; Ver 'windeployqt'
Copy-Item "$ssl\bin\libcrypto-3-x64.dll" $app
# Las bibliotecas del compilador van al lado: así no hace falta instalar nada más.
Copy-Item (Get-ChildItem "$vs\VC\Redist\MSVC\*\x64\Microsoft.VC*.CRT\*.dll" | Where-Object FullName -notmatch 'debug') $app -Force
# El motor solo necesita los idiomas de la interfaz en español e inglés.
Get-ChildItem "$app" -Recurse -Filter '*.pak' | Where-Object { $_.Directory.Name -eq 'qtwebengine_locales' -and $_.BaseName -notmatch '^(es|es-419|en-US|en-GB|pt-BR)$' } | Remove-Item
Get-ChildItem "$app" -Recurse -Include '*devtools*.debug.pak', '*.debug.bin' | Remove-Item

Paso 'Quickzap y su Python'
$py = '3.13.5'
$zip = Join-Path $taller 'python.zip'
if (-not (Test-Path $zip)) { Invoke-WebRequest "https://www.python.org/ftp/python/$py/python-$py-embed-amd64.zip" -OutFile $zip }
Expand-Archive $zip "$app\python"
Set-Content "$app\python\python313._pth" "python313.zip`n.`n..\quickzap`n..\actualizador" -Encoding ascii
Copy-Item -Recurse "$raiz\extras\quickzap" "$app\quickzap"
Remove-Item -Recurse -Force "$app\quickzap\tests", "$app\quickzap\docs\screenshots" -ErrorAction SilentlyContinue
New-Item -ItemType Directory "$app\actualizador" | Out-Null
Copy-Item "$raiz\scripts\motor.py", "$raiz\scripts\windows.py" "$app\actualizador"
Copy-Item "$raiz\LICENSE" $app
'{0:N0} MB en {1} archivos' -f ((Get-ChildItem $app -Recurse -File | Measure-Object Length -Sum).Sum / 1MB), (Get-ChildItem $app -Recurse -File).Count

Paso 'Instalador'
$version = [regex]::Match((Get-Content "$raiz\CMakeLists.txt" -Raw), 'project\(Bandyt VERSION ([\d.]+)').Groups[1].Value
$iscc = (Get-Command iscc -ErrorAction SilentlyContinue).Source
if (-not $iscc) { $iscc = "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe" }
& $iscc /Q "/DVersion=$version" "/DCarpeta=$app" "/O$Salida" "$PSScriptRoot\bandyt.iss"; Ver 'Inno Setup'
Get-FileHash "$Salida\Bandyt-windows.exe" | ForEach-Object { "version $version  sha256 $($_.Hash.ToLower())  {0:N0} MB" -f ((Get-Item $_.Path).Length / 1MB) }
