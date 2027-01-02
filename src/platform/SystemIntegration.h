#pragma once
#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>

// Lo que depende del escritorio: portapapeles, archivos y navegador predeterminado.
class SystemIntegration : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool canSetDefault READ canSetDefault CONSTANT)
public:
    using QObject::QObject;
    Q_INVOKABLE void copy(const QString &text);
    // Para contraseñas: se borra a los 30 s y se pide no guardarla en historiales.
    Q_INVOKABLE void copyBriefly(const QString &text);
    // Devuelve al sistema la memoria que quedó libre tras cerrar pestañas.
    Q_INVOKABLE void trimMemory();
    Q_INVOKABLE void trimSoon();
    Q_INVOKABLE bool openFile(const QString &path);
    // Borra un archivo de contraseñas recién importado. Solo acepta .csv.
    Q_INVOKABLE static bool removeExport(const QUrl &file);
    Q_INVOKABLE void showInFolder(const QString &path);
    // Impresoras de CUPS: [{value, text}], la predeterminada primero.
    Q_INVOKABLE QVariantList printers() const;
    // options: printer, copies, pages ("1-3,5"), duplex, gray. Borra el archivo al terminar.
    Q_INVOKABLE bool print(const QString &path, const QVariantMap &options);
    Q_INVOKABLE static bool validPages(const QString &pages);
    Q_INVOKABLE static QString temporaryPdf();
    // De dónde toma el motor Widevine para Netflix y similares, o vacío si no está.
    Q_INVOKABLE static QString protectedVideo();
    // Grupos de DefaultApps: web, pdf, images, media, mail.
    Q_INVOKABLE bool isDefault(const QString &group) const;
    Q_INVOKABLE bool makeDefault(const QString &group);
    void refreshMenuEntry(); // un rato después de abrir, para no demorar el inicio
    bool canSetDefault() const;

private:
    QTimer m_trim;
};
