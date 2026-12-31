#include "RequestFilter.h"
#include "ThreatList.h"
#include <QFile>

RequestFilter::RequestFilter(const QString &listPath, QObject *parent) : QWebEngineUrlRequestInterceptor(parent)
{
    QFile f(listPath);
    if (f.open(QIODevice::ReadOnly))
        for (const QByteArray &line : f.readAll().split('\n'))
            if (const QByteArray t = line.trimmed(); !t.isEmpty() && !t.startsWith('#'))
                m_hosts.insert(QString::fromLatin1(t));
}

bool RequestFilter::covers(const QSet<QString> &set, const QString &host)
{
    // "a.b.ejemplo.com" coincide con "ejemplo.com".
    for (qsizetype from = 0; from >= 0;) {
        if (set.contains(host.mid(from)))
            return true;
        const qsizetype dot = host.indexOf('.', from);
        from = dot < 0 ? -1 : dot + 1;
    }
    return false;
}

bool RequestFilter::sameSite(const QString &a, const QString &b)
{
    // Aproximación suficiente: últimas dos etiquetas, o tres si la penúltima es
    // corta y la última es de país (com.ar, co.uk).
    const auto site = [](const QString &h) {
        const auto p = h.split('.');
        const bool country = p.size() > 2 && p.last().size() == 2 && p[p.size() - 2].size() <= 3;
        return QStringList(p.mid(std::max<qsizetype>(0, p.size() - (country ? 3 : 2)))).join('.');
    };
    return site(a) == site(b);
}

bool RequestFilter::needsRealAgent(const QString &host)
{
    return host == QLatin1String("accounts.google.com") || host == QLatin1String("accounts.youtube.com");
}

void RequestFilter::interceptRequest(QWebEngineUrlRequestInfo &info)
{
    if (!m_realAgent.isEmpty() && needsRealAgent(info.requestUrl().host()))
        info.setHttpHeader("User-Agent", m_realAgent);
    // La página principal la frena la interfaz, con una explicación.
    if (info.resourceType() == QWebEngineUrlRequestInfo::ResourceTypeMainFrame)
        return;
    const QString host = info.requestUrl().host();
    if (m_threats && m_threats->matches(host))
        return info.block(true);
    if (!m_enabled)
        return;
    const QString page = info.firstPartyUrl().host();
    if (host.isEmpty() || page.isEmpty() || !covers(m_hosts, host) || sameSite(host, page) || covers(m_exceptions, page))
        return;
    info.block(true);
    ++m_blocked;
    emit blockedChanged();
}
