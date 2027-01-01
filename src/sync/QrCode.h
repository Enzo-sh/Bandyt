#pragma once
#include <QByteArray>
#include <QStringList>

// Código QR de un texto corto (hasta 213 bytes, corrección media). Cada fila es un texto
// de '0' y '1'; vacío si no entra.
QStringList qrCode(const QByteArray &text);
