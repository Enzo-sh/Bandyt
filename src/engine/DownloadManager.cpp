#include "DownloadManager.h"
#include "Settings.h"
#include "UrlTools.h"
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QSet>
#include <QStandardPaths>

static const QString kHeld = ".sin-confirmar";

static QString shownName(const QString &path)
{
    const QString n = QFileInfo(path).fileName();
    return n.endsWith(kHeld) ? n.chopped(kHeld.size()) : n;
}

DownloadManager::DownloadManager(Database *db, Settings *settings, QObject *parent)
    : QAbstractListModel(parent), m_db(db), m_settings(settings)
{
    // Lo que estaba en curso al cerrar ya no se puede retomar.
    db->query("UPDATE downloads SET state='cancelled' WHERE state IN ('progress','paused')");
    auto q = db->query("SELECT id,url,path,mime,total,received,state FROM downloads ORDER BY id DESC LIMIT 500");
    while (q.next()) {
        Item i;
        i.id = q.value(0).toLongLong();
        i.url = q.value(1).toString();
        i.path = q.value(2).toString();
        i.mime = q.value(3).toString();
        i.total = q.value(4).toLongLong();
        i.received = q.value(5).toLongLong();
        i.state = q.value(6).toString();
        m_nextId = std::max(m_nextId, i.id + 1);
        m_items << i;
    }
    connect(settings, &Settings::changed, this, [this](const QString &key) {
        if (key == "downloadDir")
            emit directoryChanged();
    });
}

QString DownloadManager::directory() const
{
    const QString custom = m_settings->get("downloadDir").toString();
    if (!custom.isEmpty() && QFileInfo(custom).isDir())
        return custom;
    const QString std = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    return std.isEmpty() ? QDir::homePath() : std;
}

QString DownloadManager::safeName(const QString &name)
{
    // Los dos puntos van primero: en Windows separan la unidad, o esconden otro contenido en el mismo archivo.
    QString n = QFileInfo(QString(name).replace(':', '_')).fileName();
    for (QChar &c : n)
        if (c.unicode() < 32 || QString("<>:\"/\\|?*").contains(c))
            c = '_';
    while (n.startsWith('.') || n.startsWith(' '))
        n.remove(0, 1);
    while (n.endsWith('.') || n.endsWith(' '))
        n.chop(1);
    return n.isEmpty() ? QString("descarga") : n.right(200);
}

QString DownloadManager::freePath(const QString &dir, const QString &name, const QStringList &taken)
{
    const QDir d(dir);
    const QFileInfo info(name);
    QString suffix = info.suffix();
    QString base = info.completeBaseName();
    if (base.endsWith(".tar")) {
        base.chop(4);
        suffix.prepend("tar.");
    }
    QString candidate = name;
    for (int i = 1; QFileInfo::exists(d.filePath(candidate)) || taken.contains(d.filePath(candidate)); ++i)
        candidate = QString("%1 (%2)%3").arg(base).arg(i).arg(suffix.isEmpty() ? QString() : '.' + suffix);
    return d.filePath(candidate);
}

void DownloadManager::take(QWebEngineDownloadRequest *r, bool isPrivate)
{
    QStringList taken;
    for (const Item &i : std::as_const(m_items))
        if (i.request)
            taken << i.path << i.target;
    const QString dir = directory();
    QDir().mkpath(dir);
    const QString path = freePath(dir, safeName(r->suggestedFileName()), taken);

    Item item;
    item.id = m_nextId++;
    item.path = path;
    item.url = r->url().scheme() == "data" ? QString("data:") : r->url().toString();
    item.mime = r->mimeType();
    item.state = "progress";
    item.total = r->totalBytes();
    item.isPrivate = isPrivate;
    item.request = r;
    item.tickAt = QDateTime::currentMSecsSinceEpoch();
    const qint64 id = item.id;

    r->setDownloadDirectory(QFileInfo(path).absolutePath());
    r->setDownloadFileName(QFileInfo(path).fileName());
    connect(r, &QWebEngineDownloadRequest::stateChanged, this, [this, id] { onState(id); });
    connect(r, &QWebEngineDownloadRequest::isPausedChanged, this, [this, id] { onState(id); });
    connect(r, &QWebEngineDownloadRequest::receivedBytesChanged, this, [this, id] { onBytes(id); });
    connect(r, &QWebEngineDownloadRequest::totalBytesChanged, this, [this, id] { onBytes(id); });

    beginInsertRows({}, 0, 0);
    m_items.prepend(item);
    endInsertRows();
    store(item);
    r->accept();
    emit countChanged();
    emit activeChanged();
    emit progressChanged();
    emit started(QFileInfo(path).fileName());
    if (m_settings->get("askDownload").toBool())
        emit locationNeeded(id, QUrl::fromLocalFile(path));
}

int DownloadManager::rowOf(qint64 id) const
{
    for (int i = 0; i < m_items.size(); ++i)
        if (m_items[i].id == id)
            return i;
    return -1;
}

void DownloadManager::touch(int row) { emit dataChanged(index(row), index(row)); }

void DownloadManager::onBytes(qint64 id)
{
    const int row = rowOf(id);
    if (row < 0 || !m_items[row].request)
        return;
    Item &i = m_items[row];
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    i.total = i.request->totalBytes();
    // Como mucho cuatro refrescos por segundo, sin importar la velocidad.
    if (now - i.tickAt < 250)
        return;
    const qint64 bytes = i.request->receivedBytes();
    const double instant = double(bytes - i.tickBytes) * 1000.0 / double(now - i.tickAt);
    i.speed = i.speed > 0 ? i.speed * 0.7 + instant * 0.3 : instant;
    i.received = bytes;
    i.tickAt = now;
    i.tickBytes = bytes;
    touch(row);
    emit progressChanged();
}

void DownloadManager::onState(qint64 id)
{
    const int row = rowOf(id);
    if (row < 0 || !m_items[row].request)
        return;
    Item &i = m_items[row];
    auto *r = i.request.data();
    i.received = r->receivedBytes();
    if (r->totalBytes() > 0)
        i.total = r->totalBytes();
    const QString before = i.state;
    switch (r->state()) {
    case QWebEngineDownloadRequest::DownloadCompleted:
        i.state = "done";
        i.total = std::max(i.total, i.received);
        if (!i.target.isEmpty() && i.target != i.path) {
            QFile::remove(i.target); // el diálogo ya confirmó el reemplazo
            if (QFile::rename(i.path, i.target))
                i.path = i.target;
        }
        if (m_settings->get("warnDownloads").toBool() && isRisky(i.path)) {
            // Con otra extensión no se puede abrir por accidente desde la carpeta.
            const QString held = i.path + kHeld;
            QFile::remove(held);
            if (QFile::rename(i.path, held)) {
                i.path = held;
                i.target.clear();
                i.state = "risky";
            }
        }
        break;
    case QWebEngineDownloadRequest::DownloadCancelled: i.state = "cancelled"; break;
    case QWebEngineDownloadRequest::DownloadInterrupted: i.state = "failed"; break;
    default: i.state = r->isPaused() ? "paused" : "progress";
    }
    i.speed = 0;
    if (before == i.state)
        return;
    const bool over = i.state == "done" || i.state == "failed";
    const QString name = shownName(i.target.isEmpty() ? i.path : i.target);
    const bool risky = i.state == "risky";
    const bool ok = i.state == "done";
    store(i);
    touch(row);
    if (i.state == "done" || i.state == "cancelled" || risky) {
        r->disconnect(this);
        i.request.clear(); // el pedido y sus búferes se liberan acá
    }
    emit activeChanged();
    emit progressChanged();
    if (over)
        emit finished(id, name, ok);
    if (risky)
        emit riskFound(id, name);
}

bool DownloadManager::isRisky(const QString &name)
{
    static const QSet<QString> kinds{"exe", "msi", "msix", "bat", "cmd", "com", "scr", "pif", "ps1", "vbs", "vbe", "wsf", "hta", "lnk", "reg", "cpl",
                                     "dll", "jar", "sh", "bash", "run", "deb", "rpm", "appimage", "flatpakref", "snap", "desktop", "py",
                                     "pkg", "dmg", "app", "command", "apk", "xpi", "crx"};
    return kinds.contains(QFileInfo(name).suffix().toLower());
}

void DownloadManager::keep(qint64 id)
{
    const int row = rowOf(id);
    if (row < 0 || m_items[row].state != "risky")
        return;
    Item &i = m_items[row];
    const QFileInfo clean(i.path.chopped(kHeld.size()));
    const QString path = freePath(clean.absolutePath(), clean.fileName());
    if (QFile::rename(i.path, path))
        i.path = path;
    i.state = "done";
    store(i);
    touch(row);
}

void DownloadManager::discard(qint64 id)
{
    const int row = rowOf(id);
    if (row < 0 || m_items[row].state != "risky")
        return;
    QFile::remove(m_items[row].path);
    m_items[row].state = "cancelled";
    store(m_items[row]);
    touch(row);
}

void DownloadManager::store(const Item &i)
{
    if (i.isPrivate)
        return;
    m_db->query("INSERT INTO downloads(id,url,path,mime,total,received,state,started) VALUES(?,?,?,?,?,?,?,?)"
                " ON CONFLICT(id) DO UPDATE SET path=excluded.path, total=excluded.total, received=excluded.received,"
                " state=excluded.state",
                {i.id, i.url, i.path, i.mime, i.total, i.received, i.state, QDateTime::currentMSecsSinceEpoch()});
}

void DownloadManager::pause(qint64 id)
{
    if (const int r = rowOf(id); r >= 0 && m_items[r].request)
        m_items[r].request->pause();
}

void DownloadManager::resume(qint64 id)
{
    if (const int r = rowOf(id); r >= 0 && m_items[r].request) {
        m_items[r].request->resume();
        onState(id);
    }
}

void DownloadManager::cancel(qint64 id)
{
    const int r = rowOf(id);
    if (r < 0)
        return;
    if (m_items[r].request)
        m_items[r].request->cancel();
}

void DownloadManager::cancelAll()
{
    for (const Item &i : std::as_const(m_items))
        if (i.request)
            i.request->cancel();
}

void DownloadManager::removeEntry(qint64 id)
{
    const int row = rowOf(id);
    if (row < 0 || m_items[row].state == "progress" || m_items[row].state == "paused" || m_items[row].state == "risky")
        return;
    m_db->query("DELETE FROM downloads WHERE id=?", {id});
    beginRemoveRows({}, row, row);
    m_items.removeAt(row);
    endRemoveRows();
    emit countChanged();
}

void DownloadManager::clearFinished()
{
    for (int i = count() - 1; i >= 0; --i)
        removeEntry(m_items[i].id);
}

void DownloadManager::chooseLocation(qint64 id, const QUrl &file)
{
    const int row = rowOf(id);
    if (row < 0)
        return;
    if (file.isEmpty()) {
        const QString path = m_items[row].path;
        const bool finished = m_items[row].state == "done";
        cancel(id);
        if (finished) { // era tan chica que terminó antes de elegir
            QFile::remove(path);
            m_items[row].state = "cancelled";
            store(m_items[row]);
            touch(row);
        }
        return;
    }
    Item &i = m_items[row];
    i.target = file.toLocalFile();
    if (i.state == "done" && i.target != i.path) {
        QFile::remove(i.target);
        if (QFile::rename(i.path, i.target))
            i.path = i.target;
        store(i);
    }
    touch(row);
}

int DownloadManager::active() const
{
    int n = 0;
    for (const Item &i : m_items)
        n += i.state == "progress" || i.state == "paused";
    return n;
}

double DownloadManager::progress() const
{
    qint64 total = 0, received = 0;
    for (const Item &i : m_items) {
        if (i.state != "progress" && i.state != "paused")
            continue;
        if (i.total <= 0)
            return -1; // tamaño desconocido
        total += i.total;
        received += i.received;
    }
    return total > 0 ? double(received) / double(total) : 0;
}

QString DownloadManager::detail(const Item &i) const
{
    const QLocale l(QLocale::Spanish);
    const auto size = [&](qint64 b) { return l.formattedDataSize(b, 1, QLocale::DataSizeTraditionalFormat); };
    if (i.state == "done")
        return size(i.total);
    if (i.state == "cancelled")
        return "Cancelada";
    if (i.state == "risky")
        return i.url.startsWith("http:") ? "Puede dañar tu equipo y llegó sin cifrar. ¿Conservarlo?" : "Este tipo de archivo puede dañar tu equipo. ¿Conservarlo?";
    if (i.state == "failed")
        return i.request ? "Se interrumpió. Podés reintentar." : "Falló";
    QString s = i.total > 0 ? size(i.received) + " de " + size(i.total) : size(i.received);
    if (i.state == "paused")
        return s + ", en pausa";
    if (i.speed > 1) {
        s += ", " + size(qint64(i.speed)) + "/s";
        if (i.total > 0) {
            const qint64 secs = qint64(double(i.total - i.received) / i.speed);
            s += secs < 60 ? QString(", faltan %1 s").arg(std::max<qint64>(1, secs))
                           : QString(", faltan %1 min").arg((secs + 30) / 60);
        }
    }
    return s;
}

QVariant DownloadManager::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= count())
        return {};
    const Item &i = m_items[index.row()];
    const QString shown = i.target.isEmpty() ? i.path : i.target;
    switch (role) {
    case Id: return i.id;
    case Name: return shownName(shown);
    case Path: return i.path;
    case Url: return i.url;
    case State: return i.state;
    case Received: return i.received;
    case Total: return i.total;
    case Fraction: return i.total > 0 ? double(i.received) / double(i.total) : 0.0;
    case Detail: return i.state == "done" && !QFileInfo::exists(i.path) ? QString("El archivo ya no está") : detail(i);
    case Exists: return i.state == "done" && QFileInfo::exists(i.path);
    }
    return {};
}

QHash<int, QByteArray> DownloadManager::roleNames() const
{
    return {{Id, "downloadId"}, {Name, "name"}, {Path, "path"}, {Url, "url"}, {State, "status"},
            {Received, "received"}, {Total, "total"}, {Fraction, "fraction"}, {Detail, "detail"}, {Exists, "fileExists"}};
}
