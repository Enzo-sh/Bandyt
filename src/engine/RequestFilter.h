#pragma once
#include <QHash>
#include <QWebEngineUrlRequestInterceptor>

class AdBlocker;
class ThreatList;

// Corta los pedidos de publicidad y rastreo, según las reglas de AdBlocker.
// Lo que no se descarga no gasta red, CPU ni memoria.
class RequestFilter : public QWebEngineUrlRequestInterceptor
{
    Q_OBJECT
    Q_PROPERTY(int blocked READ blocked NOTIFY blockedChanged)
public:
    explicit RequestFilter(AdBlocker *ads, QObject *parent = nullptr);
    void interceptRequest(QWebEngineUrlRequestInfo &info) override;

    // Páginas de acceso que revisan si el navegador dice la verdad sobre sí mismo.
    static bool needsRealAgent(const QString &host);
    void setRealAgent(const QByteArray &agent) { m_realAgent = agent; }
    void setThreats(const ThreatList *t) { m_threats = t; }
    int blocked() const { return m_blocked; }
    // Pedidos cortados en un sitio desde que se abrió su última página.
    Q_INVOKABLE int blockedOn(const QString &host) const { return m_perPage.value(host); }
    static bool sameSite(const QString &a, const QString &b);

signals:
    void blockedChanged();

private:
    AdBlocker *m_ads;
    QHash<QString, int> m_perPage;
    const ThreatList *m_threats = nullptr;
    int m_blocked = 0;
    QByteArray m_realAgent;
};
