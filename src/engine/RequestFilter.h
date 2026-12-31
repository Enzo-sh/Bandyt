#pragma once
#include <QSet>
#include <QWebEngineUrlRequestInterceptor>

class ThreatList;

// Corta pedidos de terceros a dominios de publicidad y rastreo conocidos.
// Lo que no se descarga no gasta red, CPU ni memoria.
class RequestFilter : public QWebEngineUrlRequestInterceptor
{
    Q_OBJECT
    Q_PROPERTY(int blocked READ blocked NOTIFY blockedChanged)
public:
    explicit RequestFilter(const QString &listPath, QObject *parent = nullptr);
    void interceptRequest(QWebEngineUrlRequestInfo &info) override;

    // Páginas de acceso que revisan si el navegador dice la verdad sobre sí mismo.
    static bool needsRealAgent(const QString &host);
    void setRealAgent(const QByteArray &agent) { m_realAgent = agent; }
    void setThreats(const ThreatList *t) { m_threats = t; }
    void setEnabled(bool on) { m_enabled = on; }
    void setExceptions(const QStringList &hosts) { m_exceptions = {hosts.begin(), hosts.end()}; }
    int blocked() const { return m_blocked; }
    int rules() const { return int(m_hosts.size()); }
    bool matches(const QString &host) const { return covers(m_hosts, host); }
    static bool sameSite(const QString &a, const QString &b);

signals:
    void blockedChanged();

private:
    static bool covers(const QSet<QString> &set, const QString &host);
    QSet<QString> m_hosts, m_exceptions;
    const ThreatList *m_threats = nullptr;
    bool m_enabled = true;
    int m_blocked = 0;
    QByteArray m_realAgent;
};
