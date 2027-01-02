#!/usr/bin/env bash
# Instala Bandyt para tu usuario, sin permisos de administrador.
#   ./scripts/instalar.sh             usa el ejecutable incluido
#   ./scripts/instalar.sh --compilar  compila desde el código
#   ./scripts/instalar.sh --paquete   lo usa el .deb la primera vez: el menú y el permiso ya los puso él
set -euo pipefail
RAIZ="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DESTINO="${XDG_DATA_HOME:-$HOME/.local/share}/bandyt-app"
MOTOR="$DESTINO/motor"
MAMBA="$DESTINO/bin/micromamba"
export MAMBA_ROOT_PREFIX="$DESTINO/cache"
COMPILAR=0; [ "${1:-}" = "--compilar" ] && COMPILAR=1
PAQUETE=0; [ "${1:-}" = "--paquete" ] && PAQUETE=1

aviso() { printf '\n\033[1m%s\033[0m\n' "$*"; }
fallar() { printf '\nError: %s\n' "$*" >&2; exit 1; }
[ "$(id -u)" -ne 0 ] || fallar "ejecutalo con tu usuario, sin sudo."
[ "$(uname -s)-$(uname -m)" = "Linux-x86_64" ] || fallar "este instalador es para Linux de 64 bits (x86_64)."
command -v python3 >/dev/null || fallar "falta python3. Instalalo con: sudo apt install python3"
command -v curl >/dev/null || fallar "falta curl. Instalalo con: sudo apt install curl"
[ "$(df -Pk "$HOME" | awk 'NR==2{print $4}')" -gt 3500000 ] || fallar "hacen falta unos 3,5 GB libres durante la instalación."
mkdir -p "$DESTINO"

if [ ! -x "$MAMBA" ]; then
    aviso "1/4 Descargando el gestor de paquetes"
    curl -fL --progress-bar https://conda.anaconda.org/conda-forge/linux-64/micromamba-2.10.0-1.tar.bz2 | tar -xj -C "$DESTINO" bin/micromamba
fi

EJECUTABLE="$RAIZ/bin/bandyt"
if [ "$COMPILAR" = 1 ]; then
    aviso "2/4 Compilando Bandyt"
    TALLER="$DESTINO/taller"
    "$MAMBA" create -y -q -p "$TALLER" -c conda-forge --override-channels qt6-webengine=6.11.2 qt6-main=6.11.2 cxx-compiler cmake ninja patchelf
    "$MAMBA" run -p "$TALLER" cmake -S "$RAIZ" -B "$TALLER/obra" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBANDYT_TESTS=OFF -DCMAKE_PREFIX_PATH="$TALLER"
    "$MAMBA" run -p "$TALLER" cmake --build "$TALLER/obra"
    "$MAMBA" run -p "$TALLER" cmake --install "$TALLER/obra" --strip --prefix "$TALLER/listo"
    EJECUTABLE="$TALLER/listo/bin/bandyt"
    "$TALLER/bin/patchelf" --force-rpath --set-rpath '$ORIGIN/../lib' "$EJECUTABLE"
fi
[ -f "$EJECUTABLE" ] || fallar "no está bin/bandyt. Probá con --compilar."

aviso "3/4 Preparando el motor web (unos 250 MB)"
install -m644 "$RAIZ/scripts/entorno.sh" "$DESTINO/entorno.sh"
install -m644 "$RAIZ/scripts/motor.py" "$DESTINO/motor.py"
mkdir -p "$DESTINO/quickzap"
cp -r "$RAIZ/extras/quickzap/." "$DESTINO/quickzap/"
python3 "$DESTINO/motor.py" instalar "$EJECUTABLE"
"$MAMBA" clean -a -y -q >/dev/null 2>&1 || true

aviso "4/4 Integrando con el escritorio"
cat > "$DESTINO/bandyt" <<LANZADOR
#!/usr/bin/env bash
. "$DESTINO/entorno.sh"
usar_sistema
exec "$MOTOR/bin/bandyt" "\$@"
LANZADOR
chmod +x "$DESTINO/bandyt"
[ "$PAQUETE" = 0 ] || { aviso "Listo"; exit 0; }
mkdir -p "$HOME/.local/bin" "$HOME/.local/share/applications" "$HOME/.local/share/icons/hicolor/scalable/apps"
ln -sf "$DESTINO/bandyt" "$HOME/.local/bin/bandyt"
install -m644 "$RAIZ/assets/logo/app-icon.svg" "$HOME/.local/share/icons/hicolor/scalable/apps/bandyt.svg"
cat > "$HOME/.local/share/applications/bandyt.desktop" <<ENTRADA
[Desktop Entry]
Type=Application
Name=Bandyt
GenericName=Navegador web
Comment=Navegador web
Exec="$DESTINO/bandyt" %U
Icon=bandyt
Terminal=false
StartupNotify=true
StartupWMClass=bandyt
Categories=Network;WebBrowser;
Keywords=internet;web;navegador;browser;
MimeType=x-scheme-handler/http;x-scheme-handler/https;text/html;application/xhtml+xml;application/pdf;image/png;image/jpeg;image/gif;image/webp;image/avif;image/svg+xml;video/webm;video/ogg;audio/webm;audio/ogg;audio/flac;x-scheme-handler/mailto;text/xml;application/xml;application/json;application/rss+xml;multipart/related;application/x-mimearchive;
Actions=ventana;privada;

[Desktop Action ventana]
Name=Ventana nueva
Exec="$DESTINO/bandyt" --new-window

[Desktop Action privada]
Name=Ventana privada
Exec="$DESTINO/bandyt" --private
ENTRADA
command -v update-desktop-database >/dev/null && update-desktop-database "$HOME/.local/share/applications" 2>/dev/null || true

# Chromium aísla cada página con espacios de nombres. Ubuntu y derivados pueden
# restringirlos; Bandyt no se abre sin aislamiento, y no conviene desactivarlo.
if ! unshare -Ur true 2>/dev/null; then
    aviso "Falta un paso: tu sistema restringe el aislamiento de procesos."
    echo "Autorizá solo a Bandyt con:"
    echo "  sudo bash \"$RAIZ/scripts/autorizar-aislamiento.sh\" \"$DESTINO\""
fi
aviso "Listo. Buscá Bandyt en el menú de aplicaciones, o ejecutá: $HOME/.local/bin/bandyt"
