#include "ThreatList.h"
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QNetworkReply>
#include <QSaveFile>
#include <algorithm>

// Datos de URLhaus (abuse.ch), OpenPhish y PhishTank, reunidos por el proyecto malware-filter.
static const QStringList kSources{
    "https://malware-filter.gitlab.io/malware-filter/urlhaus-filter-agh-online.txt",
    "https://malware-filter.gitlab.io/malware-filter/phishing-filter-agh.txt"};
static constexpr qint64 kMaxAge = 5 * 3600; // las listas se publican dos veces por día

static quint64 digest(QByteArrayView host)
{
    const QByteArray h = QCryptographicHash::hash(host, QCryptographicHash::Sha256);
    quint64 v;
    memcpy(&v, h.constData(), sizeof v);
    return v;
}

ThreatList::ThreatList(const QString &dataDir, QObject *parent) : QObject(parent), m_path(dataDir + "/amenazas.txt")
{
    connect(&m_timer, &QTimer::timeout, this, [this] {
        m_timer.start(3600 * 1000);
        if (!m_updated.isValid() || m_updated.secsTo(QDateTime::currentDateTime()) > kMaxAge)
            update();
    });
}

void ThreatList::setEnabled(bool on)
{
    if (on == m_enabled)
        return;
    m_enabled = on;
    if (on) {
        openCache();
        m_timer.start(m_updated.isValid() ? 60 * 1000 : 5 * 1000);
    } else {
        m_timer.stop();
        m_hashes = {};
    }
    emit changed();
}

void ThreatList::openCache()
{
    QFile f(m_path);
    if (!f.open(QIODevice::ReadOnly))
        return;
    load(f.readAll());
    m_updated = QFileInfo(m_path).lastModified();
}

int ThreatList::load(const QByteArray &text)
{
    QVector<quint64> next;
    next.reserve(text.count('\n'));
    for (qsizetype from = 0; from < text.size();) {
        qsizetype end = text.indexOf('\n', from);
        if (end < 0)
            end = text.size();
        QByteArrayView line = QByteArrayView(text).sliced(from, end - from).trimmed();
        if (line.startsWith("||") && line.endsWith('^')) // ||dominio^
            line = line.sliced(2, line.size() - 3);
        // Se saltean comentarios y cualquier cosa que no sea un dominio.
        if (!line.isEmpty() && line[0] != '#' && line[0] != '!' && line.contains('.') && !line.contains(' ') && !line.contains('/') && !line.contains('*'))
            next << digest(line);
        from = end + 1;
    }
    std::sort(next.begin(), next.end());
    next.erase(std::unique(next.begin(), next.end()), next.end());
    next.squeeze();
    m_hashes = next;
    return count();
}

bool ThreatList::matches(const QString &host) const
{
    if (!m_enabled || m_hashes.isEmpty() || host.isEmpty())
        return false;
    const QByteArray h = host.toLower().toUtf8();
    // El dominio y sus padres, sin llegar al sufijo solo ("com").
    for (qsizetype from = 0; from >= 0;) {
        const qsizetype dot = h.indexOf('.', from);
        if (dot < 0)
            return false;
        if (std::binary_search(m_hashes.begin(), m_hashes.end(), digest(QByteArrayView(h).sliced(from))))
            return true;
        from = dot + 1;
    }
    return false;
}

void ThreatList::update()
{
    if (m_busy || !m_enabled)
        return;
    m_busy = true;
    m_incoming.clear();
    emit changed();
    fetch(0);
}

void ThreatList::fetch(int index)
{
    const QStringList sources = qEnvironmentVariableIsSet("BANDYT_AMENAZAS") ? QStringList{qEnvironmentVariable("BANDYT_AMENAZAS")} : kSources;
    if (index >= sources.size()) {
        m_busy = false;
        const auto previous = m_hashes;
        // Una lista casi vacía es un error del servidor, no una buena noticia.
        if (load(m_incoming) * 4 < previous.size()) {
            m_hashes = previous;
            m_failed = true;
        } else {
            m_failed = false;
            QSaveFile f(m_path);
            if (f.open(QIODevice::WriteOnly) && f.write(m_incoming) == m_incoming.size() && f.commit())
                m_updated = QDateTime::currentDateTime();
        }
        m_incoming.clear();
        m_incoming.squeeze();
        emit changed();
        return;
    }
    QNetworkRequest r{QUrl(sources[index])};
    r.setTransferTimeout(60000);
    auto *reply = m_net.get(r);
    connect(reply, &QNetworkReply::finished, this, [this, reply, index] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            m_busy = false;
            m_failed = true;
            m_incoming.clear();
            emit changed();
            return;
        }
        m_incoming += reply->readAll() + '\n';
        fetch(index + 1);
    });
}

QString ThreatList::status() const
{
    if (!m_enabled)
        return "Desactivado";
    if (m_busy)
        return "Actualizando la lista…";
    if (m_hashes.isEmpty())
        return m_failed ? "Sin lista: no se pudo descargar. Por ahora no hay protección" : "La lista se descarga en unos segundos";
    const QLocale l(QLocale::Spanish);
    return l.toString(count()) + " sitios en la lista, del " + l.toString(m_updated, "d 'de' MMMM, HH:mm")
        + (m_failed ? ". La última actualización falló" : "");
}
