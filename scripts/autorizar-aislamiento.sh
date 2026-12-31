#!/usr/bin/env bash
# Permite que el motor de Bandyt cree su propio aislamiento (sandbox) en sistemas
# que lo restringen con AppArmor. No afecta a ningún otro programa.
set -euo pipefail
[ "$(id -u)" -eq 0 ] || { echo "Ejecutalo con sudo."; exit 1; }
BASE="$(realpath "${1:?Indicá la carpeta de Bandyt, por ejemplo ~/.local/share/bandyt-app}")"
[ -x "$BASE/motor/bin/bandyt" ] || { echo "No encuentro Bandyt en $BASE"; exit 1; }
[ -d /etc/apparmor.d ] || { echo "Este sistema no usa AppArmor."; exit 1; }
cat > /etc/apparmor.d/bandyt <<PERFIL
abi <abi/4.0>,
include <tunables/global>
profile bandyt "$BASE/motores/*/{bin/bandyt,lib/qt6/QtWebEngineProcess}" flags=(unconfined) {
  userns,
  include if exists <local/bandyt>
}
PERFIL
apparmor_parser -r /etc/apparmor.d/bandyt
echo "Listo. Ya podés abrir Bandyt."
