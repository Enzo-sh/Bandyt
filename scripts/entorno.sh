# Variables que necesita el motor empaquetado para usar lo del sistema:
# fuentes, teclado (acentos), D-Bus y diálogos de archivos nativos.
usar_sistema() {
    [ -e /etc/fonts/fonts.conf ] && export FONTCONFIG_FILE="${FONTCONFIG_FILE:-/etc/fonts/fonts.conf}" FONTCONFIG_PATH="${FONTCONFIG_PATH:-/etc/fonts}"
    [ -d /usr/share/X11/xkb ] && export XKB_CONFIG_ROOT="${XKB_CONFIG_ROOT:-/usr/share/X11/xkb}" QT_XKB_CONFIG_ROOT="${QT_XKB_CONFIG_ROOT:-/usr/share/X11/xkb}"
    [ -d /usr/share/X11/locale ] && export XLOCALEDIR="${XLOCALEDIR:-/usr/share/X11/locale}"
    [ -S /run/dbus/system_bus_socket ] && export DBUS_SYSTEM_BUS_ADDRESS="${DBUS_SYSTEM_BUS_ADDRESS:-unix:path=/run/dbus/system_bus_socket}"
    export QT_QPA_PLATFORMTHEME="${QT_QPA_PLATFORMTHEME:-xdgdesktopportal}"
    # Módulos de otras instalaciones de Qt no son compatibles con esta.
    unset QT_PLUGIN_PATH QML_IMPORT_PATH QML2_IMPORT_PATH LD_LIBRARY_PATH
}
