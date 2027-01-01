#include "BookmarkModel.h"
#include "UrlTools.h"
#include <QDateTime>
#include <QFile>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTextStream>

BookmarkStore *BookmarkModel::s_store = nullptr;

qint64 BookmarkStore::add(const QUrl &url, const QString &title, const QString &folder, const QString &icon)
{
    if (url.isEmpty())
        return 0;
    if (const qint64 existing = idFor(url))
        return existing;
    auto q = m_db->query("INSERT INTO bookmarks(url,title,folder,icon,position,created) VALUES(?,?,?,?,"
                         "(SELECT coalesce(max(position),0)+1 FROM bookmarks),?)",
                         {url.toString(), title.isEmpty() ? url.toString() : title,
                          folder.isNull() ? QString("") : folder.trimmed(), icon.isNull() ? QString("") : icon,
                          QDateTime::currentMSecsSinceEpoch()});
    const qint64 id = q.lastInsertId().toLongLong();
    touch();
    return id;
}

bool BookmarkStore::update(qint64 id, const QString &title, const QString &url, const QString &folder)
{
    const QUrl parsed = UrlTools::asAddress(url);
    if (parsed.isEmpty() || title.trimmed().isEmpty())
        return false;
    m_db->query("UPDATE bookmarks SET title=?, url=?, folder=? WHERE id=?",
                {title.trimmed(), parsed.toString(), folder.isNull() ? QString("") : folder.trimmed(), id});
    touch();
    return true;
}

void BookmarkStore::remove(qint64 id)
{
    m_db->query("DELETE FROM bookmarks WHERE id=?", {id});
    touch();
}

void BookmarkStore::move(qint64 id, int newPosition)
{
    const QString folder = entry(id).value("folder").toString();
    QList<qint64> ids;
    auto q = m_db->query("SELECT id FROM bookmarks WHERE folder=? ORDER BY position,id", {folder});
    while (q.next())
        ids << q.value(0).toLongLong();
    const int from = int(ids.indexOf(id));
    if (from < 0 || newPosition < 0 || newPosition >= ids.size() || from == newPosition)
        return;
    ids.move(from, newPosition);
    m_db->transaction();
    for (int i = 0; i < ids.size(); ++i)
        m_db->query("UPDATE bookmarks SET position=? WHERE id=?", {i, ids[i]});
    m_db->commit();
    touch();
}

qint64 BookmarkStore::idFor(const QUrl &url) const
{
    if (url.isEmpty())
        return 0;
    auto q = m_db->query("SELECT id FROM bookmarks WHERE url=? LIMIT 1", {url.toString()});
    return q.next() ? q.value(0).toLongLong() : 0;
}

QVariantMap BookmarkStore::entry(qint64 id) const
{
    auto q = m_db->query("SELECT url,title,folder FROM bookmarks WHERE id=?", {id});
    if (!q.next())
        return {};
    return {{"id", id}, {"url", q.value(0)}, {"title", q.value(1)}, {"folder", q.value(2)}};
}

QStringList BookmarkStore::folders() const
{
    QStringList out;
    auto q = m_db->query("SELECT DISTINCT folder FROM bookmarks WHERE folder<>'' ORDER BY folder COLLATE NOCASE");
    while (q.next())
        out << q.value(0).toString();
    return out;
}

int BookmarkStore::addMany(const QList<Importer::Mark> &marks)
{
    if (marks.isEmpty())
        return 0;
    int added = 0;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    m_db->transaction();
    for (const auto &m : marks) {
        if (idFor(m.url))
            continue;
        m_db->query("INSERT INTO bookmarks(url,title,folder,position,created) VALUES(?,?,?,"
                    "(SELECT coalesce(max(position),0)+1 FROM bookmarks),?)",
                    {m.url.toString(), m.title.isEmpty() ? m.url.toString() : m.title, m.folder.isNull() ? QString("") : m.folder,
                     m.at > 0 ? std::min(m.at, now) : now});
        ++added;
    }
    m_db->commit();
    if (added)
        touch();
    return added;
}

static QString unescape(QString s)
{
    return s.replace("&lt;", "<").replace("&gt;", ">").replace("&quot;", "\"").replace("&#39;", "'").replace("&amp;", "&");
}

int BookmarkStore::importHtml(const QUrl &file)
{
    QFile f(file.toLocalFile());
    if (!f.open(QIODevice::ReadOnly) || f.size() > 64 * 1024 * 1024)
        return -1;
    const QString html = QString::fromUtf8(f.readAll());
    static const QRegularExpression token("<H3([^>]*)>(.*?)</H3>|<A\\s[^>]*HREF=\"([^\"]*)\"[^>]*>(.*?)</A>|<DL|</DL>",
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    QStringList stack;
    QString pending;
    QList<Importer::Mark> marks;
    auto it = token.globalMatch(html);
    while (it.hasNext()) {
        const auto m = it.next();
        const QString all = m.captured(0);
        if (all.startsWith("<H3", Qt::CaseInsensitive)) {
            // La barra de otros navegadores se importa como nuestra barra.
            pending = m.captured(1).contains("PERSONAL_TOOLBAR_FOLDER", Qt::CaseInsensitive) ? QString("")
                                                                                             : unescape(m.captured(2));
        } else if (all.startsWith("<DL", Qt::CaseInsensitive)) {
            stack << pending;
            pending.clear();
        } else if (all.startsWith("</DL", Qt::CaseInsensitive)) {
            if (!stack.isEmpty())
                stack.removeLast();
        } else {
            const QUrl url(unescape(m.captured(3)));
            if (url.scheme() == "http" || url.scheme() == "https" || url.scheme() == "file")
                marks << Importer::Mark{url, unescape(m.captured(4)), stack.isEmpty() ? QString() : stack.last(), 0};
        }
    }
    return addMany(marks);
}

bool BookmarkStore::exportHtml(const QUrl &file) const
{
    QSaveFile f(file.toLocalFile());
    if (!f.open(QIODevice::WriteOnly))
        return false;
    QTextStream out(&f);
    out << "<!DOCTYPE NETSCAPE-Bookmark-file-1>\n<META HTTP-EQUIV=\"Content-Type\" CONTENT=\"text/html; charset=UTF-8\">\n"
           "<TITLE>Bookmarks</TITLE>\n<H1>Bookmarks</H1>\n<DL><p>\n";
    const auto writeFolder = [&](const QString &folder) {
        auto q = m_db->query("SELECT url,title,created FROM bookmarks WHERE folder=? ORDER BY position,id", {folder});
        while (q.next())
            out << "    <DT><A HREF=\"" << q.value(0).toString().toHtmlEscaped() << "\" ADD_DATE=\""
                << q.value(2).toLongLong() / 1000 << "\">" << q.value(1).toString().toHtmlEscaped() << "</A>\n";
    };
    out << "  <DT><H3 PERSONAL_TOOLBAR_FOLDER=\"true\">Barra de marcadores</H3>\n  <DL><p>\n";
    writeFolder("");
    out << "  </DL><p>\n";
    for (const QString &folder : folders()) {
        out << "  <DT><H3>" << folder.toHtmlEscaped() << "</H3>\n  <DL><p>\n";
        writeFolder(folder);
        out << "  </DL><p>\n";
    }
    out << "</DL><p>\n";
    out.flush();
    return f.commit();
}

BookmarkModel::BookmarkModel(QObject *parent) : QAbstractListModel(parent)
{
    connect(s_store, &BookmarkStore::changed, this, &BookmarkModel::reload);
    reload();
}

void BookmarkModel::reload()
{
    QString sql = "SELECT id,url,title,folder,icon FROM bookmarks";
    QStringList where;
    QVariantList args;
    if (!m_all) {
        where << "folder=?";
        args << (m_folder.isNull() ? QString("") : m_folder);
    }
    for (const QString &w : m_query.split(' ', Qt::SkipEmptyParts)) {
        where << "(title LIKE ? ESCAPE '\\' OR url LIKE ? ESCAPE '\\')";
        args << UrlTools::likePattern(w) << UrlTools::likePattern(w);
    }
    if (!where.isEmpty())
        sql += " WHERE " + where.join(" AND ");
    beginResetModel();
    m_rows.clear();
    auto q = s_store->db()->query(sql + " ORDER BY folder<>'', folder COLLATE NOCASE, position, id", args);
    while (q.next())
        m_rows << Row{q.value(0).toLongLong(), q.value(1).toString(), q.value(2).toString(),
                      q.value(3).toString(), q.value(4).toString()};
    endResetModel();
    emit countChanged();
}

QVariant BookmarkModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= count())
        return {};
    const Row &r = m_rows[index.row()];
    switch (role) {
    case Id: return r.id;
    case Url: return r.url;
    case Title: return r.title;
    case Folder: return r.folder;
    case Icon: return r.icon;
    }
    return {};
}

QHash<int, QByteArray> BookmarkModel::roleNames() const
{
    return {{Id, "bookmarkId"}, {Url, "url"}, {Title, "title"}, {Folder, "folder"}, {Icon, "iconSource"}};
}
