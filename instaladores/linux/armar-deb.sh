#!/usr/bin/env bash
# Arma Bandyt-linux.deb: se instala con doble clic en Ubuntu, Pop!_OS, Mint, Debian y derivados.
#   armar-deb.sh <carpeta de salida>
# El paquete trae Bandyt; el motor web (250 MB) lo baja cada usuario la primera vez, y desde
# ahí Bandyt se actualiza solo, sin contraseña de administrador.
set -euo pipefail
SALIDA="$(realpath "${1:?Indicá la carpeta de salida}")"
RAIZ="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"; AQUI="$RAIZ/instaladores/linux"
VERSION=$(sed -n 's/^project(Bandyt VERSION \([0-9.]*\).*/\1/p' "$RAIZ/CMakeLists.txt")
P=$(mktemp -d); trap 'rm -rf -- "${P:?}"' EXIT
chmod 755 "$P"
D="$P/usr/lib/bandyt"
install -Dm755 "$RAIZ/bin/bandyt" "$D/bin/bandyt"
install -Dm755 "$AQUI/bandyt" "$P/usr/bin/bandyt"
install -Dm644 "$AQUI/primera_vez.py" "$D/primera_vez.py"
for f in instalar.sh entorno.sh motor.py; do install -Dm644 "$RAIZ/scripts/$f" "$D/scripts/$f"; done
install -Dm644 "$RAIZ/assets/logo/app-icon.svg" "$D/assets/logo/app-icon.svg"
install -Dm644 "$RAIZ/assets/logo/app-icon.svg" "$P/usr/share/icons/hicolor/scalable/apps/bandyt.svg"
mkdir -p "$D/extras"; (cd "$RAIZ/extras" && tar cf - --exclude=tests --exclude=__pycache__ --exclude=screenshots --exclude=.github quickzap) | tar xf - -C "$D/extras"
install -Dm644 "$AQUI/bandyt.desktop" "$P/usr/share/applications/bandyt.desktop"
sed "s/@VERSION@/$VERSION/; s/@FECHA@/$(date +%F)/" "$AQUI/io.github.enzo_sh.Bandyt.metainfo.xml" | install -Dm644 /dev/stdin "$P/usr/share/metainfo/io.github.enzo_sh.Bandyt.metainfo.xml"
install -Dm644 "$AQUI/apparmor" "$D/apparmor"
install -Dm644 "$RAIZ/LICENSE" "$P/usr/share/doc/bandyt/copyright"
mkdir "$P/DEBIAN"
for s in postinst postrm; do install -m755 "$AQUI/$s" "$P/DEBIAN/$s"; done
cat > "$P/DEBIAN/control" <<C
Package: bandyt
Version: $VERSION
Section: web
Priority: optional
Architecture: amd64
Maintainer: Enzo-sh <357169780+Enzo-sh@users.noreply.github.com>
Installed-Size: $(du -sk "$P/usr" | cut -f1)
Depends: python3, python3-gi, gir1.2-gtk-3.0, librsvg2-common, curl, bzip2, gpgv, ubuntu-keyring | ubuntu-archive-keyring
Recommends: speech-dispatcher | espeak-ng
Provides: www-browser
Homepage: https://github.com/Enzo-sh/Bandyt
Description: Navegador web liviano, con una IA local
 Bloquea anuncios, traduce páginas en tu equipo y se detiene cuando usás otro programa.
 La primera vez descarga el motor web, unos 250 MB.
C
find "$P" -type d -exec chmod 755 {} +
dpkg-deb --root-owner-group -Zxz --build "$P" "$SALIDA/Bandyt-linux.deb" >/dev/null
echo "Listo: $SALIDA/Bandyt-linux.deb ($VERSION)"
