#pragma once
#include <QByteArray>
#include <QString>

// Guarda la clave maestra donde el sistema protege los secretos del usuario:
// Secret Service en Linux (GNOME Keyring, KWallet) y DPAPI en Windows.
class KeyStore
{
public:
    // Devuelve la clave de 32 bytes, creándola si no existe. Vacía si falló.
    static QByteArray masterKey(const QString &dataDir, QString *error);
};
