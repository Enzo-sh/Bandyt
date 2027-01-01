#include "AdBlocker.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QNetworkReply>
#include <QSaveFile>
#include <QThreadPool>
#include <QUrl>
#ifdef __GLIBC__
#include <malloc.h>
#endif
#include "RequestFilter.h"

static constexpr qint64 kMaxAge = 2 * 86400;

// EasyList y sus derivadas (GPLv3 / CC BY-SA). No se incluyen en Bandyt: se bajan de sus autores.
static QStringList sources(const QString &list)
{
    if (qEnvironmentVariableIsSet("BANDYT_FILTROS"))
        return {qEnvironmentVariable("BANDYT_FILTROS") + '/' + list + ".txt"};
    const QString mirror = "https://raw.githubusercontent.com/uBlockOrigin/uAssetsCDN/main/thirdparties/";
    if (list == "anuncios")
        return {mirror + "easylist.txt"};
    if (list == "rastreo")
        return {mirror + "easyprivacy.txt"};
    if (list == "espanol") {
        QStringList out;
        for (const char *part : {"adservers", "thirdparty", "general_block", "specific_block", "general_hide", "specific_hide", "allowlist", "allowlist_general_hide"})
            out << QString("https://raw.githubusercontent.com/easylist/easylistspanish/master/easylistspanish/easylistspanish_%1.txt").arg(part);
        return out;
    }
    return {};
}

static QByteArray readAll(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

AdBlocker::AdBlocker(const QString &dataDir, const QString &builtin, QObject *parent) : QObject(parent), m_dir(dataDir + "/filtros")
{
    // La lista incluida protege desde el primer segundo y sin conexión.
    for (const QByteArray &line : readAll(builtin).split('\n'))
        if (const QByteArray t = line.trimmed(); !t.isEmpty() && !t.startsWith('#'))
            m_builtin += "||" + t + "^$third-party\n";
    m_soon.setSingleShot(true);
    m_soon.setInterval(0);
    connect(&m_soon, &QTimer::timeout, this, &AdBlocker::compile);
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, [this] {
        bool missing = false;
        for (const QString &l : std::as_const(m_lists))
            missing = missing || !QFile::exists(cached(l));
        if (missing || !m_updated.isValid() || m_updated.secsTo(QDateTime::currentDateTime()) > kMaxAge)
            update();
        m_timer.start(3600 * 1000);
    });
}

void AdBlocker::schedule()
{
    if (!m_enabled)
        return;
    m_soon.start();
    m_timer.start(4000);
}

void AdBlocker::setEnabled(bool on)
{
    if (on == m_enabled)
        return;
    m_enabled = on;
    if (on) {
        schedule();
    } else {
        ++m_round;
        m_timer.stop();
        m_soon.stop();
        m_filter.reset();
        m_queue.clear();
        m_busy = false;
    }
    emit changed();
}

void AdBlocker::setLists(const QStringList &names)
{
    if (names == m_lists)
        return;
    m_lists = names;
    schedule();
}

void AdBlocker::setOwnRules(const QString &rules)
{
    m_own = rules.toUtf8();
    if (m_enabled)
        m_soon.start();
}

void AdBlocker::setExceptions(const QStringList &hosts) { m_exceptions = hosts; }

bool AdBlocker::excepted(const QString &host) const
{
    for (const QString &e : m_exceptions)
        if (host == e || host.endsWith('.' + e))
            return true;
    return false;
}

void AdBlocker::compile()
{
    const int round = ++m_round;
    QStringList paths;
    m_updated = {};
    for (const QString &l : std::as_const(m_lists))
        if (const QFileInfo i(cached(l)); i.exists() && (!m_updated.isValid() || i.lastModified() < m_updated))
            paths << i.filePath(), m_updated = i.lastModified();
        else if (i.exists())
            paths << i.filePath();
    QThreadPool::globalInstance()->start([this, round, paths, texts = QList<QByteArray>{m_builtin, m_own}]() mutable {
        for (const QString &p : paths)
            texts << readAll(p);
        auto f = AdFilter::compile(texts);
        texts.clear();
#ifdef __GLIBC__
        malloc_trim(0); // el texto de las listas son varios MB que ya no hacen falta
#endif
        QMetaObject::invokeMethod(this, [this, round, f] {
            if (round != m_round || !m_enabled)
                return;
            m_filter = f;
            m_pageUrl.clear();
            emit changed();
        });
    });
}

void AdBlocker::update()
{
    if (m_busy || !m_enabled || m_lists.isEmpty())
        return;
    m_queue.clear();
    for (const QString &l : std::as_const(m_lists))
        for (const QString &s : sources(l))
            m_queue << std::pair(l, QUrl(s));
    m_busy = true;
    m_failed = false;
    m_incoming.clear();
    emit changed();
    fetch();
}

void AdBlocker::fetch()
{
    if (m_queue.isEmpty()) {
        m_busy = false;
        m_soon.start();
        emit changed();
        return;
    }
    const auto [list, url] = m_queue.takeFirst();
    QNetworkRequest r{url};
    r.setTransferTimeout(60000);
    auto *reply = m_net.get(r);
    connect(reply, &QNetworkReply::finished, this, [this, reply, list] {
        reply->deleteLater();
        if (!m_busy)
            return;
        const auto skip = [&] { // cada lista se guarda entera o no se toca
            m_failed = true;
            m_incoming.clear();
            while (!m_queue.isEmpty() && m_queue.first().first == list)
                m_queue.removeFirst();
        };
        if (reply->error() != QNetworkReply::NoError) {
            skip();
            return fetch();
        }
        m_incoming += reply->readAll() + '\n';
        if (m_queue.isEmpty() || m_queue.first().first != list) {
            const qint64 before = QFileInfo(cached(list)).size();
            // Una página de error o una lista vacía no reemplaza a la buena.
            if (m_incoming.size() * 4 < before || m_incoming.trimmed().startsWith('<') || !QDir().mkpath(m_dir)) {
                skip();
            } else {
                QSaveFile f(cached(list));
                if (!f.open(QIODevice::WriteOnly) || f.write(m_incoming) != m_incoming.size() || !f.commit())
                    m_failed = true;
            }
            m_incoming = {};
        }
        fetch();
    });
}

QString AdBlocker::status() const
{
    if (!m_enabled)
        return "Desactivado";
    if (m_busy)
        return "Actualizando las listas…";
    const QLocale l(QLocale::Spanish);
    const QString rules = l.toString(count()) + " reglas";
    if (!m_updated.isValid())
        return m_failed ? rules + " incluidas. No se pudieron descargar las listas completas" : rules + ". Las listas completas se descargan en unos segundos";
    return rules + ", del " + l.toString(m_updated, "d 'de' MMMM") + (m_failed ? ". La última actualización falló" : "");
}

QByteArray AdBlocker::hostOf(const QByteArray &url)
{
    const qsizetype from = url.indexOf("://");
    if (from < 0)
        return {};
    qsizetype end = from + 3;
    while (end < url.size() && url[end] != '/' && url[end] != '?' && url[end] != '#')
        ++end;
    QByteArray h = url.mid(from + 3, end - from - 3);
    h = h.mid(h.lastIndexOf('@') + 1);
    const qsizetype colon = h.lastIndexOf(':');
    return colon > 0 && !h.endsWith(']') ? h.first(colon) : h;
}

const AdFilter::Page &AdBlocker::page(const QByteArray &url, const QByteArray &host) const
{
    if (url != m_pageUrl) {
        m_page = m_filter ? m_filter->page(url, host) : AdFilter::Page();
        m_pageUrl = url;
    }
    return m_page;
}

QStringList AdBlocker::hide(const QString &address, const QStringList &names, bool first) const
{
    const QByteArray url = address.toLower().toUtf8(), host = hostOf(url);
    if (!m_enabled || !m_hiding || !m_filter || host.isEmpty() || excepted(QString::fromUtf8(host)))
        return {};
    const auto p = m_filter->page(url, host);
    return (first ? m_filter->selectors(host, p) : QStringList()) + m_filter->present(names, host, p);
}

QStringList AdBlocker::holes(const QString &address, const QStringList &frames) const
{
    const QByteArray url = address.toLower().toUtf8(), host = hostOf(url);
    QStringList out;
    if (!m_enabled || !m_filter || excepted(QString::fromUtf8(host)) || m_filter->page(url, host).allow)
        return out;
    for (const QString &f : frames) {
        const QByteArray u = f.toLower().toUtf8(), h = hostOf(u);
        if (!h.isEmpty() && m_filter->blocks(u, h, host, AdFilter::Frame, !RequestFilter::sameSite(QString::fromUtf8(h), QString::fromUtf8(host))))
            out << f;
    }
    return out;
}
