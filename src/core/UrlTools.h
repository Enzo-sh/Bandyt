#pragma once
#include <QObject>
#include <QUrl>
#include <QVariantList>

class Settings;

// Interpretación de lo que se escribe en la barra de direcciones y formato de URLs.
class UrlTools : public QObject
{
    Q_OBJECT
public:
    explicit UrlTools(Settings *settings, QObject *parent = nullptr) : QObject(parent), m_settings(settings) {}

    // Devuelve una dirección si el texto parece una; si no, una búsqueda.
    // Un mailto: como mensaje nuevo en un correo web.
    static QUrl mailUrl(const QString &mailto, const QString &service);
    Q_INVOKABLE QUrl resolve(const QString &text) const;
    // Vacío si el texto no es una dirección.
    Q_INVOKABLE static QUrl asAddress(const QString &text);
    Q_INVOKABLE QUrl searchUrl(const QString &terms) const;
    // Como searchUrl, pero siempre en un buscador web: Quickzap no puede buscar en sí misma.
    Q_INVOKABLE QUrl webSearchUrl(const QString &terms) const;
    // Lo que se buscó, si la dirección es una página de resultados de un buscador conocido.
    Q_INVOKABLE QString searchedText(const QUrl &url) const;
    Q_INVOKABLE QString engineName() const;
    Q_INVOKABLE static QVariantList engines();
    Q_INVOKABLE static bool isValidTemplate(const QString &t);
    // Red local o equipo propio: no se les exige HTTPS.
    Q_INVOKABLE static bool isLocalHost(const QString &host);
    // El dominio como se muestra. Si mezcla alfabetos para imitar a otro (аpple.com
    // con una "а" cirílica) se muestra en su forma técnica, xn--...
    Q_INVOKABLE static QString safeHost(const QString &host);
    Q_INVOKABLE static QString prettyHost(const QUrl &url);
    // Partes para resaltar el dominio: {before, host, after}
    Q_INVOKABLE static QVariantMap parts(const QUrl &url);
    Q_INVOKABLE static QString host(const QUrl &url) { return url.host(); }
    Q_INVOKABLE static QString origin(const QUrl &url);
    Q_INVOKABLE static QString readable(const QUrl &url);
    Q_INVOKABLE static QUrl withScheme(const QUrl &url, const QString &scheme);
    Q_INVOKABLE static QString localPath(const QUrl &url) { return url.toLocalFile(); }
    // Se ofrece aparte solo si no es ya el buscador elegido.
    bool assistantOffered() const;
    static QString likePattern(const QString &word);

private:
    Settings *m_settings;
};
