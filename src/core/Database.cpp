#include "Database.h"
#include <QDebug>
#include <QSqlError>
#include <QUuid>
#include <QVariant>

Database::Database(const QString &path)
    : m_name(QUuid::createUuid().toString(QUuid::Id128)),
      m_db(QSqlDatabase::addDatabase("QSQLITE", m_name))
{
    m_db.setDatabaseName(path);
    if (!m_db.open()) {
        qWarning() << "No se pudo abrir la base de datos" << path << m_db.lastError().text();
        return;
    }
    query("PRAGMA journal_mode=WAL");
    query("PRAGMA synchronous=NORMAL");
    query("PRAGMA foreign_keys=ON");
    query("PRAGMA cache_size=-1024"); // 1 MB alcanza para estos volúmenes
    migrate();
}

Database::~Database()
{
    m_db.close();
    m_db = {};
    QSqlDatabase::removeDatabase(m_name);
}

QSqlQuery Database::query(const QString &sql, const QVariantList &args) const
{
    QSqlQuery q(m_db);
    q.setForwardOnly(true);
    if (!q.prepare(sql)) {
        qWarning() << "SQL inválido:" << sql << q.lastError().text();
        return q;
    }
    for (const auto &a : args)
        q.addBindValue(a);
    if (!q.exec())
        qWarning() << "Falló la consulta:" << sql << q.lastError().text();
    return q;
}

void Database::migrate()
{
    int version = 0;
    {
        auto q = query("PRAGMA user_version");
        if (q.next())
            version = q.value(0).toInt();
    }
    if (version < 1) {
        transaction();
        query("CREATE TABLE urls(id INTEGER PRIMARY KEY, url TEXT UNIQUE NOT NULL, title TEXT NOT NULL DEFAULT '',"
              " icon TEXT NOT NULL DEFAULT '', visits INTEGER NOT NULL DEFAULT 0, last_visit INTEGER NOT NULL DEFAULT 0)");
        query("CREATE TABLE visits(id INTEGER PRIMARY KEY, url_id INTEGER NOT NULL REFERENCES urls(id) ON DELETE CASCADE,"
              " at INTEGER NOT NULL)");
        query("CREATE INDEX visits_at ON visits(at DESC)");
        query("CREATE INDEX visits_url ON visits(url_id)");
        query("CREATE INDEX urls_rank ON urls(visits DESC, last_visit DESC)");
        query("CREATE TABLE bookmarks(id INTEGER PRIMARY KEY, url TEXT NOT NULL, title TEXT NOT NULL,"
              " folder TEXT NOT NULL DEFAULT '', icon TEXT NOT NULL DEFAULT '', position INTEGER NOT NULL DEFAULT 0,"
              " created INTEGER NOT NULL)");
        query("CREATE INDEX bookmarks_url ON bookmarks(url)");
        query("CREATE TABLE downloads(id INTEGER PRIMARY KEY, url TEXT NOT NULL, path TEXT NOT NULL, mime TEXT,"
              " total INTEGER NOT NULL DEFAULT 0, received INTEGER NOT NULL DEFAULT 0, state TEXT NOT NULL,"
              " started INTEGER NOT NULL)");
        query("CREATE TABLE permissions(origin TEXT NOT NULL, type TEXT NOT NULL, allowed INTEGER NOT NULL,"
              " PRIMARY KEY(origin, type))");
        query("CREATE TABLE tiles(id INTEGER PRIMARY KEY, url TEXT NOT NULL, title TEXT NOT NULL,"
              " position INTEGER NOT NULL)");
        query("PRAGMA user_version=1");
        commit();
    }
    if (version < 2) {
        transaction();
        query("CREATE TABLE logins(id INTEGER PRIMARY KEY, origin TEXT NOT NULL, username TEXT NOT NULL,"
              " secret BLOB NOT NULL, changed INTEGER NOT NULL, UNIQUE(origin, username))");
        query("CREATE TABLE login_never(origin TEXT PRIMARY KEY)");
        query("PRAGMA user_version=2");
        commit();
    }
    if (version < 3) {
        // Para sincronizar: cuándo cambió cada marcador y cuáles se borraron. Lo llevan los
        // disparadores, así ningún camino del programa se lo puede olvidar.
        const QString now = "CAST((julianday('now')-2440587.5)*86400000 AS INTEGER)";
        transaction();
        query("ALTER TABLE bookmarks ADD COLUMN changed INTEGER NOT NULL DEFAULT 0");
        query("UPDATE bookmarks SET changed=created");
        query("CREATE TABLE bookmarks_gone(url TEXT PRIMARY KEY, at INTEGER NOT NULL)");
        query("CREATE TRIGGER bookmarks_added AFTER INSERT ON bookmarks BEGIN"
              " UPDATE bookmarks SET changed=" + now + " WHERE id=NEW.id AND changed=0;"
              " DELETE FROM bookmarks_gone WHERE url=NEW.url; END");
        query("CREATE TRIGGER bookmarks_edited AFTER UPDATE OF url,title,folder ON bookmarks"
              " WHEN OLD.url<>NEW.url OR OLD.title<>NEW.title OR OLD.folder<>NEW.folder BEGIN"
              " UPDATE bookmarks SET changed=" + now + " WHERE id=NEW.id;"
              " INSERT OR REPLACE INTO bookmarks_gone(url,at) SELECT OLD.url," + now + " WHERE OLD.url<>NEW.url;"
              " DELETE FROM bookmarks_gone WHERE url=NEW.url; END");
        query("CREATE TRIGGER bookmarks_removed AFTER DELETE ON bookmarks BEGIN"
              " INSERT OR REPLACE INTO bookmarks_gone(url,at) VALUES(OLD.url," + now + "); END");
        query("PRAGMA user_version=3");
        commit();
    }
    if (version < 4) {
        // Texto de las páginas visitadas. Se va con la dirección, la borre quien la borre.
        transaction();
        query("CREATE VIRTUAL TABLE page_text USING fts5(body, tokenize='unicode61 remove_diacritics 2')");
        auto made = query("SELECT 1 FROM sqlite_master WHERE name='page_text'");
        if (made.next()) {
            made.finish();
            query("CREATE TABLE page_seen(id INTEGER PRIMARY KEY, at INTEGER NOT NULL)");
            query("CREATE INDEX page_seen_at ON page_seen(at)");
            query("CREATE TRIGGER urls_gone AFTER DELETE ON urls BEGIN DELETE FROM page_text WHERE rowid=OLD.id;"
                  " DELETE FROM page_seen WHERE id=OLD.id; END");
        }
        query("PRAGMA user_version=4");
        commit();
    }
}
