#!/usr/bin/env bash
# Arma y firma los archivos de una versión, para subirlos a GitHub Releases.
#   preparar-publicacion.sh <carpeta con las claves> <Bandyt-android.apk> <código de versión de Android> <versión de Android> <salida> [<suma sha256 de Bandyt-windows.exe>]
# El instalador de Windows lo arma GitHub (Actions, Windows) y su suma sale en el registro.
# La carpeta de claves nunca se publica. Se usa desde un repositorio git con todo confirmado.
set -euo pipefail
[ $# = 5 ] || [ $# = 6 ] || { sed -n 2,5p "$0"; exit 1; }
WINDOWS="${6:-}"; [ -z "$WINDOWS" ] || [[ "$WINDOWS" =~ ^[0-9a-f]{64}$ ]] || { echo "La suma de Windows no es válida" >&2; exit 1; }
CLAVE="$1/actualizaciones.pem"; APK="$2"; COD="$3"; VANDROID="$4"; SALIDA="$5"
cd "$(dirname "${BASH_SOURCE[0]}")/.."
VERSION=$(sed -n 's/^project(Bandyt VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
[ -f "$CLAVE" ] || { echo "Falta $CLAVE" >&2; exit 1; }
[ -z "$(git status --porcelain)" ] || { echo "Hay cambios sin confirmar en git" >&2; exit 1; }
mkdir -p "$SALIDA"
git archive --format=tar --prefix=Bandyt/ HEAD -- . ':!android' | gzip -9n > "$SALIDA/Bandyt-linux.tar.gz"
cp "$APK" "$SALIDA/Bandyt-android.apk"
bash instaladores/linux/armar-deb.sh "$SALIDA"
suma() { sha256sum "$SALIDA/$1" | cut -d' ' -f1; }
cat > "$SALIDA/version.json" <<J
{"etiqueta": "v$VERSION",
 "linux": {"version": "$VERSION", "archivo": "Bandyt-linux.tar.gz", "sha256": "$(suma Bandyt-linux.tar.gz)"},
${WINDOWS:+ \"windows\": {\"version\": \"$VERSION\", \"archivo\": \"Bandyt-windows.exe\", \"sha256\": \"$WINDOWS\"\},
} "android": {"codigo": $COD, "version": "$VANDROID", "archivo": "Bandyt-android.apk", "sha256": "$(suma Bandyt-android.apk)"}}
J
openssl dgst -sha256 -sign "$CLAVE" -out "$SALIDA/version.json.sig" "$SALIDA/version.json"
python3 -m json.tool "$SALIDA/version.json" >/dev/null
echo "Listo: subí los archivos de $SALIDA a la versión v$VERSION.${WINDOWS:+ Falta Bandyt-windows.exe, que se baja de GitHub Actions.}"
