#include "SuggestionModel.h"
#include "HistoryStore.h"
#include "TabModel.h"
#include "UrlTools.h"
#include <QSet>

Database *SuggestionModel::s_db = nullptr;
UrlTools *SuggestionModel::s_urls = nullptr;
static constexpr int kMax = 7;

void SuggestionModel::search(const QString &text)
{
    const QString t = text.trimmed();
    if (t.isEmpty()) {
        clear();
        return;
    }
    QList<Row> rows;
    const QUrl address = UrlTools::asAddress(t);
    if (address.isEmpty())
        rows << Row{"search", s_urls->resolve(t).toString(), t, {}};
    else
        rows << Row{"address", address.toString(), t, {}};

    QSet<QString> seen{address.toString()};
    const QStringList words = t.split(' ', Qt::SkipEmptyParts);
    if (m_tabs) {
        for (const auto &tab : m_tabs->tabs()) {
            if (rows.size() >= 3 || tab.id == m_tabs->currentId() || tab.url.scheme() == "bandyt")
                continue;
            const QString hay = tab.title + ' ' + tab.url.toString();
            const bool all = std::all_of(words.begin(), words.end(),
                                         [&](const QString &w) { return hay.contains(w, Qt::CaseInsensitive); });
            if (all && !seen.contains(tab.url.toString())) {
                seen << tab.url.toString();
                rows << Row{"tab", tab.url.toString(), tab.title, tab.icon, tab.id};
            }
        }
    }
    const auto collect = [&](const QString &kind, QString sql, const QString &order) {
        QVariantList args;
        QStringList where;
        for (const QString &w : words) {
            where << "(title LIKE ? ESCAPE '\\' OR url LIKE ? ESCAPE '\\')";
            args << UrlTools::likePattern(w) << UrlTools::likePattern(w);
        }
        auto q = s_db->query(sql + " WHERE " + where.join(" AND ") + order, args);
        while (q.next() && rows.size() < kMax) {
            const QString url = q.value(0).toString();
            if (seen.contains(url))
                continue;
            seen << url;
            rows << Row{kind, url, q.value(1).toString().isEmpty() ? url : q.value(1).toString(), q.value(2).toString()};
        }
    };
    collect("bookmark", "SELECT url,title,icon FROM bookmarks", " ORDER BY position LIMIT 3");
    collect("history", "SELECT url,title,icon FROM urls", " ORDER BY visits DESC, last_visit DESC LIMIT 12");
    if (const QString match = HistoryStore::matchQuery(t); rows.size() < kMax && address.isEmpty() && t.size() >= 4) {
        int found = 0;
        auto q = s_db->query("SELECT u.url,u.title,u.icon FROM page_text p JOIN urls u ON u.id=p.rowid WHERE p.page_text MATCH ? ORDER BY u.last_visit DESC LIMIT 6", {match});
        while (q.next() && rows.size() < kMax && found < 2) {
            const QString url = q.value(0).toString();
            if (seen.contains(url))
                continue;
            seen << url;
            ++found;
            rows << Row{"history", url, q.value(1).toString().isEmpty() ? url : q.value(1).toString(), q.value(2).toString()};
        }
    }
    // Al final: las flechas llevan primero a lo que el usuario ya conoce.
    if (address.isEmpty() && s_urls->assistantOffered())
        rows << Row{"assistant", "bandyt:quickzap?" + QString::fromUtf8(QUrl::toPercentEncoding(t)), t, {}};

    beginResetModel();
    m_rows = rows;
    endResetModel();
    emit countChanged();
}

void SuggestionModel::clear()
{
    if (m_rows.isEmpty())
        return;
    beginResetModel();
    m_rows.clear();
    endResetModel();
    emit countChanged();
}

QString SuggestionModel::completion(const QString &typed) const
{
    if (typed.size() < 2 || typed.contains(' ') || typed.contains('/') || typed.contains(':'))
        return {};
    QString like = UrlTools::likePattern(typed).mid(1);
    auto q = s_db->query("SELECT url FROM urls WHERE url LIKE ? ESCAPE '\\' OR url LIKE ? ESCAPE '\\'"
                         " OR url LIKE ? ESCAPE '\\' ORDER BY visits DESC LIMIT 1",
                         {"https://" + like, "https://www." + like, "http://" + like});
    if (!q.next())
        return {};
    const QUrl url(q.value(0).toString());
    QString host = url.host();
    if (host.startsWith("www.") && !typed.startsWith("www", Qt::CaseInsensitive))
        host = host.mid(4);
    if (url.port() != -1)
        host += ":" + QString::number(url.port());
    return host.startsWith(typed, Qt::CaseInsensitive) ? host : QString();
}

QVariantMap SuggestionModel::at(int row) const
{
    if (row < 0 || row >= count())
        return {};
    const Row &r = m_rows[row];
    return {{"kind", r.kind}, {"url", r.url}, {"title", r.title}, {"tabId", r.tabId}};
}

QVariant SuggestionModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= count())
        return {};
    const Row &r = m_rows[index.row()];
    switch (role) {
    case Kind: return r.kind;
    case Url: return r.url;
    case Title: return r.title;
    case Icon: return r.icon;
    case TabId: return r.tabId;
    }
    return {};
}

QHash<int, QByteArray> SuggestionModel::roleNames() const
{
    return {{Kind, "kind"}, {Url, "url"}, {Title, "title"}, {Icon, "iconSource"}, {TabId, "tabId"}};
}
