#pragma once
#include <QObject>
#include <QTimer>
#include <QUrl>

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
    Q_INVOKABLE void showInFolder(const QString &path);
    Q_INVOKABLE bool isDefaultBrowser() const;
    Q_INVOKABLE bool makeDefaultBrowser();
    bool canSetDefault() const;

private:
    QTimer m_trim;
};
