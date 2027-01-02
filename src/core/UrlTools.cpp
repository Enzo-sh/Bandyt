#include "UrlTools.h"
#include "Settings.h"
#include <QDir>
#include <QFileInfo>
#include <QHostAddress>
#include <QRegularExpression>
#include <QUrlQuery>
#include <algorithm>

struct Engine { const char *id, *name, *url; };
static constexpr Engine kEngines[] = {
    {"duckduckgo", "DuckDuckGo", "https://duckduckgo.com/?q=%s"},
    {"google", "Google", "https://www.google.com/search?q=%s"},
    {"brave", "Brave Search", "https://search.brave.com/search?q=%s"},
    {"bing", "Bing", "https://www.bing.com/search?q=%s"},
    {"startpage", "Startpage", "https://www.startpage.com/sp/search?query=%s"},
    {"quickzap", "Quickzap", "bandyt:quickzap?%s"},
    {"wikipedia", "Wikipedia", "https://es.wikipedia.org/w/index.php?search=%s"},
};

QVariantList UrlTools::engines()
{
    QVariantList out;
    for (const auto &e : kEngines)
        out << QVariantMap{{"value", e.id}, {"text", QLatin1String(e.id) == QLatin1String("quickzap") ? QString("Quickzap (IA local)") : QString(e.name)}};
    out << QVariantMap{{"value", "custom"}, {"text", "Personalizado"}};
    return out;
}

bool UrlTools::isValidTemplate(const QString &t)
{
    const QUrl u(QString(t).replace("%s", "x"), QUrl::StrictMode);
    return t.contains("%s") && u.isValid() && (u.scheme() == "https" || u.scheme() == "http") && !u.host().isEmpty();
}

QString UrlTools::engineName() const
{
    const QString id = m_settings->get("searchEngine").toString();
    for (const auto &e : kEngines)
        if (id == e.id)
            return e.name;
    const QString host = prettyHost(QUrl(m_settings->get("customSearch").toString().replace("%s", "x")));
    return host.isEmpty() ? QString(kEngines[0].name) : host;
}

QUrl UrlTools::searchUrl(const QString &terms) const
{
    const QString id = m_settings->get("searchEngine").toString();
    QString t = kEngines[0].url;
    if (id == "custom") {
        const QString custom = m_settings->get("customSearch").toString();
        if (isValidTemplate(custom))
            t = custom;
    } else {
        for (const auto &e : kEngines)
            if (id == e.id)
                t = e.url;
    }
    const QByteArray encoded = QUrl::toPercentEncoding(terms.trimmed());
    return QUrl::fromEncoded(t.toUtf8().replace("%s", encoded));
}

QUrl UrlTools::asAddress(const QString &input)
{
    const QString text = input.trimmed();
    if (text.isEmpty())
        return {};
    static const QRegularExpression scheme("^(https?|ftp|file|view-source|chrome|about|data|blob|bandyt):", 
                                           QRegularExpression::CaseInsensitiveOption);
    if (scheme.match(text).hasMatch()) {
        const QUrl u(text, QUrl::TolerantMode);
        return u.isValid() ? u : QUrl();
    }
    if (text.startsWith('/') && QFileInfo::exists(text))
        return QUrl::fromLocalFile(text);
    if (text.startsWith("~/") && QFileInfo::exists(QDir::homePath() + text.mid(1)))
        return QUrl::fromLocalFile(QDir::homePath() + text.mid(1));
    static const QRegularExpression space("\\s");
    if (text.contains(space) || text.startsWith('?'))
        return {};

    const QUrl u("http://" + text, QUrl::TolerantMode);
    if (!u.isValid() || u.host().isEmpty())
        return {};
    // "usuario@dominio" sin más es casi siempre un correo pegado, no una dirección.
    if (!u.userInfo().isEmpty())
        return {};
    const QString host = u.host();
    const bool ip = !QHostAddress(host).isNull() && (host.count('.') == 3 || host.contains(':'));
    if (ip && !host.contains(':') && text.section('/', 0, 0).section(':', 0, 0).count('.') != 3)
        return {}; // "3.14" no es una IP
    if (host == "localhost" || host.endsWith(".localhost") || host.endsWith(".local") || ip)
        return u;
    if (u.port() != -1 && !host.contains('.'))
        return u; // nas:8080
    static const QRegularExpression tld("\\.([a-z]{2,24}|xn--[a-z0-9-]+)\\.?$", QRegularExpression::CaseInsensitiveOption);
    if (tld.match(u.host(QUrl::FullyEncoded)).hasMatch())
        return withScheme(u, "https");
    return {};
}

QUrl UrlTools::mailUrl(const QString &mailto, const QString &service)
{
    const QUrl from(mailto.trimmed());
    if (from.scheme() != "mailto")
        return {};
    const QUrlQuery asked(from);
    QHash<QString, QString> field;
    for (const auto &[name, value] : asked.queryItems(QUrl::FullyDecoded))
        if (!field.contains(name.toLower()))
            field[name.toLower()] = value;
    QStringList to{from.path(QUrl::FullyDecoded)};
    to << field.value("to");
    to.removeAll(QString());
    const bool gmail = service != "outlook" && service != "yahoo";
    const auto enc = [](const QString &s) { return QUrl::toPercentEncoding(s); };
    QByteArray out = gmail ? "https://mail.google.com/mail/?view=cm&fs=1" : service == "yahoo" ? "https://compose.mail.yahoo.com/?" : "https://outlook.live.com/mail/0/deeplink/compose?";
    out += (gmail ? "&to=" : "to=") + enc(to.join(','));
    for (const char *k : {"cc", "bcc", "body"})
        if (!field.value(k).isEmpty())
            out += QByteArray("&") + k + '=' + enc(field.value(k));
    if (!field.value("subject").isEmpty())
        out += (gmail ? "&su=" : "&subject=") + enc(field.value("subject"));
    return QUrl::fromEncoded(out);
}

QUrl UrlTools::resolve(const QString &text) const
{
    if (text.trimmed().startsWith("mailto:", Qt::CaseInsensitive))
        return mailUrl(text, m_settings->get("mailService").toString());
    const QUrl address = asAddress(text);
    if (!address.isEmpty())
        return address;
    QString terms = text.trimmed();
    if (terms.startsWith('?'))
        terms = terms.mid(1);
    return terms.isEmpty() ? QUrl() : searchUrl(terms);
}

QUrl UrlTools::webSearchUrl(const QString &terms) const
{
    const QUrl u = searchUrl(terms);
    if (u.scheme() != "bandyt" && !u.host().endsWith("wikipedia.org"))
        return u;
    return QUrl::fromEncoded(QByteArray(kEngines[0].url).replace("%s", QUrl::toPercentEncoding(terms.trimmed())));
}

QString UrlTools::searchedText(const QUrl &url) const
{
    if (url.scheme() != "https" && url.scheme() != "http")
        return {};
    const QUrlQuery query(url);
    // Imágenes, videos y mapas no llevan respuesta.
    for (const char *other : {"tbm", "iax", "udm"})
        if (query.hasQueryItem(other))
            return {};
    QStringList templates{m_settings->get("customSearch").toString()};
    for (const auto &e : kEngines)
        if (QLatin1String(e.id) != QLatin1String("wikipedia") && QLatin1String(e.id) != QLatin1String("quickzap"))
            templates << e.url;
    static const QRegularExpression google("^www\\.google\\.[a-z.]{2,6}$");
    for (const QString &t : templates) {
        if (!isValidTemplate(t))
            continue;
        const QUrl u(QString(t).replace("%s", "BUSCADO"));
        const bool sameHost = u.host() == url.host() || (google.match(u.host()).hasMatch() && google.match(url.host()).hasMatch());
        if (!sameHost || u.path() != url.path())
            continue;
        for (const auto &item : QUrlQuery(u).queryItems())
            if (item.second == "BUSCADO")
                return QUrl::fromPercentEncoding(query.queryItemValue(item.first, QUrl::FullyEncoded).replace('+', ' ').toUtf8()).trimmed();
    }
    return {};
}

bool UrlTools::assistantOffered() const
{
    return m_settings->get("assistant").toBool() && m_settings->get("searchEngine").toString() != "quickzap";
}

bool UrlTools::isLocalHost(const QString &host)
{
    if (!host.contains('.') && !host.contains(':'))
        return true;
    for (const char *suffix : {".localhost", ".local", ".lan", ".home", ".internal", ".home.arpa"})
        if (host.endsWith(QLatin1String(suffix)))
            return true;
    const QHostAddress a(host);
    return !a.isNull() && (a.isLoopback() || a.isPrivateUse() || a.isLinkLocal() || a.isUniqueLocalUnicast());
}

QString UrlTools::safeHost(const QString &host)
{
    const QStringList labels = QString(host).split('.');
    const QString tld = labels.last();
    const bool latinTld = std::all_of(tld.begin(), tld.end(), [](QChar c) { return c.unicode() < 128; });
    for (const QString &label : labels) {
        bool latin = false, confusable = false, other = false;
        for (const uint c : label.toUcs4()) {
            const auto s = QChar::script(c);
            if (s == QChar::Script_Latin) latin = true;
            else if (s == QChar::Script_Cyrillic || s == QChar::Script_Greek || s == QChar::Script_Armenian || s == QChar::Script_Cherokee) confusable = true;
            else if (s != QChar::Script_Common && s != QChar::Script_Inherited) other = true;
        }
        // Un nombre todo en cirílico bajo ".com" también puede imitar a uno latino.
        if (confusable && (latin || other || latinTld))
            return QString::fromLatin1(QUrl::toAce(host));
    }
    return host;
}

QString UrlTools::prettyHost(const QUrl &url)
{
    if (url.isLocalFile())
        return url.fileName();
    const QString h = safeHost(url.host());
    return h.startsWith("www.") ? h.mid(4) : h;
}

QVariantMap UrlTools::parts(const QUrl &url)
{
    if (url.host().isEmpty())
        return {{"before", ""}, {"host", readable(url)}, {"after", ""}};
    QString after = url.port() == -1 ? QString() : ":" + QString::number(url.port());
    after += url.toString(QUrl::RemoveScheme | QUrl::RemoveAuthority);
    if (after == "/")
        after.clear();
    const QString before = url.scheme() == "https" || url.scheme() == "http" ? QString() : url.scheme() + "://";
    return {{"before", before}, {"host", prettyHost(url)}, {"after", after}};
}

QString UrlTools::origin(const QUrl &url)
{
    if (url.host().isEmpty())
        return url.scheme() + ":";
    return url.scheme() + "://" + url.host() + (url.port() == -1 ? QString() : ":" + QString::number(url.port()));
}

QString UrlTools::readable(const QUrl &url) { return url.toString(); }

QUrl UrlTools::withScheme(const QUrl &url, const QString &scheme)
{
    QUrl u = url;
    u.setScheme(scheme);
    return u;
}

QString UrlTools::likePattern(const QString &word)
{
    QString w = word;
    w.replace('\\', "\\\\").replace('%', "\\%").replace('_', "\\_");
    return '%' + w + '%';
}
