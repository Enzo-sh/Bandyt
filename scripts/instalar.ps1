# Compila e instala Bandyt en Windows 10/11 de 64 bits, para el usuario actual.
# Requiere Visual Studio 2022 Build Tools con "Desarrollo para el escritorio con C++".
$ErrorActionPreference = 'Stop'
$raiz = Split-Path -Parent $PSScriptRoot
$destino = Join-Path $env:LOCALAPPDATA 'Programs\Bandyt'
$motor = Join-Path $destino 'motor'
$mamba = Join-Path $destino 'micromamba.exe'
$env:MAMBA_ROOT_PREFIX = Join-Path $destino 'cache'
function Paso($t) { Write-Host "`n$t" -ForegroundColor Cyan }
function Verificar($t) { if ($LASTEXITCODE -ne 0) { throw "$t (código $LASTEXITCODE)" } }

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere) -or -not (& $vswhere -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath)) {
    throw 'Falta el compilador. Instalalo con: winget install Microsoft.VisualStudio.2022.BuildTools --override "--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"'
}
New-Item -ItemType Directory -Force $destino | Out-Null
if (-not (Test-Path $mamba)) {
    Paso '1/4 Descargando el gestor de paquetes'
    Invoke-WebRequest 'https://github.com/mamba-org/micromamba-releases/releases/latest/download/micromamba-win-64.exe' -OutFile $mamba
}
Paso '2/4 Descargando el motor web'
& $mamba create -y -q -p $motor -c conda-forge --override-channels qt6-webengine=6.140.1 qt6-main=6.12.1 openssl cxx-compiler cmake ninja
Verificar 'No se pudo descargar el motor'
Paso '3/4 Compilando Bandyt'
$obra = Join-Path $destino 'obra'
& $mamba run -p $motor cmake -S $raiz -B $obra -G Ninja -DCMAKE_BUILD_TYPE=Release -DBANDYT_TESTS=OFF "-DCMAKE_PREFIX_PATH=$motor\Library"
Verificar 'Falló la configuración'
& $mamba run -p $motor cmake --build $obra
Verificar 'Falló la compilación'
Copy-Item (Join-Path $obra 'Bandyt.exe') (Join-Path $motor 'Library\bin\Bandyt.exe') -Force
New-Item -ItemType Directory -Force (Join-Path $motor 'Library\bin\quickzap') | Out-Null
Copy-Item (Join-Path $raiz 'extras\quickzap\*') (Join-Path $motor 'Library\bin\quickzap') -Recurse -Force
Paso '4/4 Creando el acceso directo'
$acceso = (New-Object -ComObject WScript.Shell).CreateShortcut((Join-Path ([Environment]::GetFolderPath('Programs')) 'Bandyt.lnk'))
$acceso.TargetPath = Join-Path $motor 'Library\bin\Bandyt.exe'
$acceso.WorkingDirectory = Join-Path $motor 'Library\bin'
$acceso.Description = 'Navega más, con menos'
$acceso.Save()
Write-Host "`nListo. Buscá Bandyt en el menú Inicio." -ForegroundColor Green
