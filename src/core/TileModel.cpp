#include "TileModel.h"
#include "HistoryStore.h"
#include "UrlTools.h"

static constexpr int kMax = 8;

TileModel::TileModel(Database *db, HistoryStore *history, QObject *parent)
    : QAbstractListModel(parent), m_db(db), m_history(history)
{
    connect(history, &HistoryStore::changed, this, &TileModel::refresh);
    refresh();
}

void TileModel::refresh()
{
    beginResetModel();
    m_rows.clear();
    QStringList hosts;
    auto q = m_db->query("SELECT id,url,title FROM tiles ORDER BY position,id");
    while (q.next()) {
        const QString url = q.value(1).toString();
        m_rows << Row{q.value(0).toLongLong(), url, q.value(2).toString(), m_history->iconFor(url), true};
        hosts << UrlTools::prettyHost(QUrl(url));
    }
    for (const auto &v : m_history->topSites(kMax * 2)) {
        if (m_rows.size() >= kMax)
            break;
        const auto m = v.toMap();
        if (!hosts.contains(m["title"].toString()))
            m_rows << Row{0, m["url"].toString(), m["title"].toString(), m["icon"].toString(), false};
    }
    endResetModel();
}

bool TileModel::add(const QString &title, const QString &url)
{
    const QUrl u = UrlTools::asAddress(url);
    if (u.isEmpty())
        return false;
    m_db->query("INSERT INTO tiles(url,title,position) VALUES(?,?,(SELECT coalesce(max(position),0)+1 FROM tiles))",
                {u.toString(), title.trimmed().isEmpty() ? UrlTools::prettyHost(u) : title.trimmed()});
    refresh();
    return true;
}

bool TileModel::edit(qint64 id, const QString &title, const QString &url)
{
    const QUrl u = UrlTools::asAddress(url);
    if (u.isEmpty())
        return false;
    m_db->query("UPDATE tiles SET url=?, title=? WHERE id=?",
                {u.toString(), title.trimmed().isEmpty() ? UrlTools::prettyHost(u) : title.trimmed(), id});
    refresh();
    return true;
}

void TileModel::remove(qint64 id)
{
    m_db->query("DELETE FROM tiles WHERE id=?", {id});
    refresh();
}

QVariant TileModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return {};
    const Row &r = m_rows[index.row()];
    switch (role) {
    case Id: return r.id;
    case Url: return r.url;
    case Title: return r.title;
    case Icon: return r.icon;
    case Pinned: return r.pinned;
    }
    return {};
}

QHash<int, QByteArray> TileModel::roleNames() const
{
    return {{Id, "tileId"}, {Url, "url"}, {Title, "title"}, {Icon, "iconSource"}, {Pinned, "pinned"}};
}
