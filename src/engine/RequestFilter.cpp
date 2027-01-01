#include "RequestFilter.h"
#include "AdBlocker.h"
#include "ThreatList.h"

RequestFilter::RequestFilter(AdBlocker *ads, QObject *parent) : QWebEngineUrlRequestInterceptor(parent), m_ads(ads) {}

static quint16 kindOf(QWebEngineUrlRequestInfo::ResourceType t)
{
    using I = QWebEngineUrlRequestInfo;
    switch (t) {
    case I::ResourceTypeScript: case I::ResourceTypeWorker: case I::ResourceTypeSharedWorker: case I::ResourceTypeServiceWorker: return AdFilter::Script;
    case I::ResourceTypeImage: case I::ResourceTypeFavicon: return AdFilter::Image;
    case I::ResourceTypeStylesheet: return AdFilter::Style;
    case I::ResourceTypeXhr: return AdFilter::Xhr;
    case I::ResourceTypeSubFrame: return AdFilter::Frame;
    case I::ResourceTypeFontResource: return AdFilter::Font;
    case I::ResourceTypeMedia: return AdFilter::Media;
    case I::ResourceTypeWebSocket: return AdFilter::Socket;
    case I::ResourceTypePing: return AdFilter::Ping;
    case I::ResourceTypeObject: case I::ResourceTypePluginResource: return AdFilter::Object;
    default: return AdFilter::Other;
    }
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
    const QString host = info.requestUrl().host();
    if (!m_realAgent.isEmpty() && needsRealAgent(host))
        info.setHttpHeader("User-Agent", m_realAgent);
    // La página principal la frena la interfaz, con una explicación.
    if (info.resourceType() == QWebEngineUrlRequestInfo::ResourceTypeMainFrame) {
        m_perPage.remove(host);
        return;
    }
    if (m_threats && m_threats->matches(host))
        return info.block(true);
    const auto filter = m_ads->filter();
    const QString page = info.firstPartyUrl().host();
    if (!filter || host.isEmpty() || page.isEmpty() || m_ads->excepted(page))
        return;
    const QByteArray url = info.requestUrl().toEncoded(QUrl::RemoveFragment).toLower(), from = page.toUtf8();
    if (!filter->blocks(url, host.toUtf8(), from, kindOf(info.resourceType()), !sameSite(host, page))
        || m_ads->page(info.firstPartyUrl().toEncoded().toLower(), from).allow)
        return;
    info.block(true);
    ++m_blocked;
    ++m_perPage[page];
    emit blockedChanged();
}
