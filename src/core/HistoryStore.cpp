#include "HistoryStore.h"
#include "UrlTools.h"
#include <QDateTime>
#include <QLocale>

HistoryStore *HistoryModel::s_store = nullptr;
static constexpr int kPage = 80;

bool HistoryStore::isRecordable(const QUrl &url)
{
    const QString s = url.scheme();
    return (s == "http" || s == "https" || s == "file") && !url.isEmpty();
}

static QString key(const QUrl &url) { return url.toString(QUrl::RemoveUserInfo); }

void HistoryStore::addVisit(const QUrl &url, const QString &title)
{
    if (!isRecordable(url))
        return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    m_db->transaction();
    m_db->query("INSERT INTO urls(url,title,visits,last_visit) VALUES(?,?,1,?) ON CONFLICT(url) DO UPDATE SET"
                " visits=visits+1, last_visit=excluded.last_visit,"
                " title=CASE WHEN excluded.title<>'' THEN excluded.title ELSE title END",
                {key(url), title.isNull() ? QString("") : title, now});
    m_db->query("INSERT INTO visits(url_id,at) SELECT id,? FROM urls WHERE url=?", {now, key(url)});
    m_db->commit();
    emit visitAdded();
}

int HistoryStore::addMany(const QList<Importer::Visit> &visits)
{
    int added = 0;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    m_db->transaction();
    for (const auto &v : visits) {
        if (!isRecordable(v.url) || v.at <= 0 || v.at > now)
            continue;
        const QString u = key(v.url);
        m_db->query("INSERT INTO urls(url,title,visits,last_visit) VALUES(?,?,0,?) ON CONFLICT(url) DO UPDATE SET"
                    " last_visit=max(last_visit,excluded.last_visit), title=CASE WHEN title='' THEN excluded.title ELSE title END",
                    {u, v.title.isNull() ? QString("") : v.title, v.at});
        auto q = m_db->query("INSERT INTO visits(url_id,at) SELECT id,? FROM urls WHERE url=? AND NOT EXISTS(SELECT 1 FROM visits WHERE url_id=urls.id AND at=?)", {v.at, u, v.at});
        if (q.numRowsAffected() > 0) {
            m_db->query("UPDATE urls SET visits=visits+1 WHERE url=?", {u});
            ++added;
        }
    }
    m_db->query("DELETE FROM urls WHERE visits<=0");
    m_db->commit();
    if (added)
        emit changed();
    return added;
}

void HistoryStore::setTitle(const QUrl &url, const QString &title)
{
    if (!title.isEmpty() && isRecordable(url))
        m_db->query("UPDATE urls SET title=? WHERE url=? AND title<>?", {title, key(url), title});
}

void HistoryStore::setIcon(const QUrl &url, const QString &icon)
{
    if (icon.isEmpty())
        return;
    if (isRecordable(url))
        m_db->query("UPDATE urls SET icon=? WHERE url=? AND icon<>?", {icon, key(url), icon});
    m_db->query("UPDATE bookmarks SET icon=? WHERE url=? AND icon<>?", {icon, key(url), icon});
}

QString HistoryStore::iconFor(const QString &url) const
{
    auto q = m_db->query("SELECT icon FROM urls WHERE url=? OR url=?",
                         {url, url.endsWith('/') ? url.chopped(1) : url + '/'});
    return q.next() ? q.value(0).toString() : QString();
}

void HistoryStore::removeVisit(qint64 visitId)
{
    m_db->transaction();
    m_db->query("UPDATE urls SET visits=visits-1 WHERE id=(SELECT url_id FROM visits WHERE id=?)", {visitId});
    m_db->query("DELETE FROM visits WHERE id=?", {visitId});
    m_db->query("DELETE FROM urls WHERE visits<=0");
    m_db->commit();
}

void HistoryStore::clearSince(qint64 sinceMs)
{
    m_db->transaction();
    m_db->query("DELETE FROM visits WHERE at>=?", {sinceMs});
    m_db->query("UPDATE urls SET visits=(SELECT count(*) FROM visits WHERE url_id=urls.id)");
    m_db->query("DELETE FROM urls WHERE visits<=0");
    m_db->commit();
    if (sinceMs == 0)
        m_db->query("VACUUM");
    emit changed();
}

QVariantList HistoryStore::topSites(int limit) const
{
    // Un acceso por sitio: la página más visitada de cada host.
    QVariantList out;
    QStringList hosts;
    auto q = m_db->query("SELECT url,title,icon FROM urls WHERE url LIKE 'http%' ORDER BY visits DESC, last_visit DESC LIMIT 200");
    while (q.next() && out.size() < limit) {
        const QString url = q.value(0).toString();
        const QString host = UrlTools::prettyHost(QUrl(url));
        if (host.isEmpty() || hosts.contains(host))
            continue;
        hosts << host;
        out << QVariantMap{{"url", url}, {"title", host}, {"icon", q.value(2)}};
    }
    return out;
}

HistoryModel::HistoryModel(QObject *parent) : QAbstractListModel(parent)
{
    connect(s_store, &HistoryStore::changed, this, &HistoryModel::reload);
}

void HistoryModel::setQuery(const QString &q)
{
    if (q == m_query)
        return;
    m_query = q;
    emit queryChanged();
    reload();
}

void HistoryModel::reload()
{
    beginResetModel();
    m_rows.clear();
    m_more = true;
    endResetModel();
    fetchMore({});
    emit countChanged();
}

void HistoryModel::fetchMore(const QModelIndex &)
{
    if (!m_more)
        return;
    QString sql = "SELECT v.id,u.url,u.title,u.icon,v.at FROM visits v JOIN urls u ON u.id=v.url_id";
    QVariantList args;
    QStringList where;
    const auto words = m_query.split(' ', Qt::SkipEmptyParts);
    for (const QString &w : words) {
        where << "(u.url LIKE ? ESCAPE '\\' OR u.title LIKE ? ESCAPE '\\')";
        const QString like = UrlTools::likePattern(w);
        args << like << like;
    }
    if (!m_rows.isEmpty()) {
        where << "(v.at<? OR (v.at=? AND v.id<?))";
        args << m_rows.last().at << m_rows.last().at << m_rows.last().id;
    }
    if (!where.isEmpty())
        sql += " WHERE " + where.join(" AND ");
    sql += QString(" ORDER BY v.at DESC, v.id DESC LIMIT %1").arg(kPage);
    auto q = s_store->db()->query(sql, args);
    QList<Row> fresh;
    while (q.next())
        fresh << Row{q.value(0).toLongLong(), q.value(1).toString(), q.value(2).toString(),
                     q.value(3).toString(), q.value(4).toLongLong()};
    m_more = fresh.size() == kPage;
    if (fresh.isEmpty())
        return;
    beginInsertRows({}, count(), count() + int(fresh.size()) - 1);
    m_rows += fresh;
    endInsertRows();
    emit countChanged();
}

void HistoryModel::remove(int row)
{
    if (row < 0 || row >= count())
        return;
    s_store->removeVisit(m_rows[row].id);
    beginRemoveRows({}, row, row);
    m_rows.removeAt(row);
    endRemoveRows();
    emit countChanged();
}

QString HistoryModel::dayLabel(qint64 at)
{
    const QDate day = QDateTime::fromMSecsSinceEpoch(at).date();
    const QDate today = QDate::currentDate();
    if (day == today)
        return "Hoy";
    if (day == today.addDays(-1))
        return "Ayer";
    QString s = QLocale(QLocale::Spanish).toString(day, day.year() == today.year() ? "dddd d 'de' MMMM"
                                                                               : "d 'de' MMMM 'de' yyyy");
    if (!s.isEmpty())
        s[0] = s[0].toUpper();
    return s;
}

QVariant HistoryModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= count())
        return {};
    const Row &r = m_rows[index.row()];
    switch (role) {
    case VisitId: return r.id;
    case Url: return r.url;
    case Title: return r.title.isEmpty() ? r.url : r.title;
    case Host: return UrlTools::prettyHost(QUrl(r.url));
    case Icon: return r.icon;
    case Time: return QDateTime::fromMSecsSinceEpoch(r.at).toString("HH:mm");
    case Day: return dayLabel(r.at);
    }
    return {};
}

QHash<int, QByteArray> HistoryModel::roleNames() const
{
    return {{VisitId, "visitId"}, {Url, "url"}, {Title, "title"}, {Host, "host"},
            {Icon, "iconSource"}, {Time, "time"}, {Day, "day"}};
}
