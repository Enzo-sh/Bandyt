#include "Importer.h"
#include "BookmarkModel.h"
#include "HistoryStore.h"
#include <QDir>
#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QThreadPool>
#include <QUuid>
#include <functional>

static constexpr int kMaxVisits = 30000; // las más recientes

QList<Importer::Root> Importer::homeRoots()
{
    QList<Root> out;
#ifdef Q_OS_WIN
    const QString local = qEnvironmentVariable("LOCALAPPDATA"), roaming = qEnvironmentVariable("APPDATA");
    out << Root{"Google Chrome", "chromium", local + "/Google/Chrome/User Data"} << Root{"Microsoft Edge", "chromium", local + "/Microsoft/Edge/User Data"}
        << Root{"Brave", "chromium", local + "/BraveSoftware/Brave-Browser/User Data"} << Root{"Vivaldi", "chromium", local + "/Vivaldi/User Data"}
        << Root{"Opera", "chromium", roaming + "/Opera Software"} << Root{"Firefox", "firefox", roaming + "/Mozilla/Firefox"};
#else
    const QString home = QDir::homePath();
    const QList<std::pair<QString, QString>> chromium{{"Google Chrome", "google-chrome"}, {"Chromium", "chromium"}, {"Brave", "BraveSoftware/Brave-Browser"},
        {"Microsoft Edge", "microsoft-edge"}, {"Vivaldi", "vivaldi"}, {"Opera", "opera"}};
    for (const auto &[name, dir] : chromium)
        out << Root{name, "chromium", home + "/.config/" + dir};
    // Las mismas, instaladas como Flatpak o Snap.
    out << Root{"Google Chrome (Flatpak)", "chromium", home + "/.var/app/com.google.Chrome/config/google-chrome"}
        << Root{"Chromium (Flatpak)", "chromium", home + "/.var/app/org.chromium.Chromium/config/chromium"}
        << Root{"Brave (Flatpak)", "chromium", home + "/.var/app/com.brave.Browser/config/BraveSoftware/Brave-Browser"}
        << Root{"Microsoft Edge (Flatpak)", "chromium", home + "/.var/app/com.microsoft.Edge/config/microsoft-edge"}
        << Root{"Chromium (Snap)", "chromium", home + "/snap/chromium/common/chromium"}
        << Root{"Firefox", "firefox", home + "/.mozilla/firefox"} << Root{"Firefox", "firefox", home + "/.config/mozilla/firefox"}
        << Root{"Firefox (Flatpak)", "firefox", home + "/.var/app/org.mozilla.firefox/.mozilla/firefox"}
        << Root{"Firefox (Snap)", "firefox", home + "/snap/firefox/common/.mozilla/firefox"};
#endif
    return out;
}

static QJsonObject readJson(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
}

QVariantList Importer::find(const QList<Root> &roots)
{
    QVariantList out;
    for (const Root &r : roots) {
        const QDir dir(r.path);
        if (!dir.exists())
            continue;
        QVariantList found;
        const QJsonObject names = r.kind == "chromium" ? readJson(r.path + "/Local State")["profile"].toObject()["info_cache"].toObject() : QJsonObject();
        for (const QFileInfo &p : dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot) + QFileInfoList{QFileInfo(r.path)}) {
            const bool profile = r.kind == "firefox" ? QFile::exists(p.filePath() + "/places.sqlite")
                                                     : QFile::exists(p.filePath() + "/Bookmarks") || QFile::exists(p.filePath() + "/History");
            if (!profile || p.fileName() == "System Profile" || p.fileName() == "Guest Profile")
                continue;
            QString label = names[p.fileName()].toObject()["name"].toString();
            if (r.kind == "firefox")
                label = p.fileName().section('.', 1);
            found << QVariantMap{{"path", p.filePath()}, {"name", r.name}, {"profile", label}, {"kind", r.kind}};
        }
        if (found.size() == 1) { // el nombre del perfil solo ayuda si hay varios
            auto only = found[0].toMap();
            only["profile"] = "";
            found[0] = only;
        }
        out += found;
    }
    return out;
}

// Abre una copia de la base, con lo que tenga pendiente de escribir.
static bool withCopy(const QString &path, const std::function<void(QSqlDatabase &)> &use, QString *error)
{
    QTemporaryDir tmp;
    const QString copy = tmp.filePath("copia.sqlite");
    if (!tmp.isValid() || !QFile::copy(path, copy)) {
        *error = "No se pudo leer el perfil.";
        return false;
    }
    if (QFile::exists(path + "-wal"))
        QFile::copy(path + "-wal", copy + "-wal");
    QFile::setPermissions(copy, QFile::ReadOwner | QFile::WriteOwner);
    const QString name = "importar-" + QUuid::createUuid().toString(QUuid::Id128);
    {
        auto db = QSqlDatabase::addDatabase("QSQLITE", name);
        db.setDatabaseName(copy);
        if (db.open())
            use(db);
        else
            *error = "No se pudo abrir el historial del otro navegador.";
        db.close();
    }
    QSqlDatabase::removeDatabase(name);
    return error->isEmpty();
}

static bool usable(const QUrl &u) { return (u.scheme() == "http" || u.scheme() == "https") && !u.host().isEmpty(); }

Importer::Haul Importer::read(const QString &kind, const QString &path, bool bookmarks, bool history)
{
    Haul out;
    if (kind == "chromium") {
        constexpr qint64 kEpoch = 11644473600000; // Chrome cuenta microsegundos desde 1601
        if (bookmarks) {
            const std::function<void(const QJsonObject &, const QString &)> walk = [&](const QJsonObject &node, const QString &folder) {
                for (const auto &v : node["children"].toArray()) {
                    const QJsonObject o = v.toObject();
                    if (o["type"] == "folder")
                        walk(o, o["name"].toString());
                    else if (const QUrl u(o["url"].toString()); usable(u))
                        out.marks << Mark{u, o["name"].toString(), folder, o["date_added"].toString().toLongLong() / 1000 - kEpoch};
                }
            };
            const QJsonObject roots = readJson(path + "/Bookmarks")["roots"].toObject();
            walk(roots["bookmark_bar"].toObject(), ""); // su barra es nuestra barra
            walk(roots["other"].toObject(), "Otros marcadores");
            walk(roots["synced"].toObject(), "Del teléfono");
        }
        if (history && QFile::exists(path + "/History"))
            withCopy(path + "/History", [&](QSqlDatabase &db) {
                QSqlQuery q(db);
                q.setForwardOnly(true);
                if (!q.exec(QString("SELECT u.url,u.title,v.visit_time FROM visits v JOIN urls u ON u.id=v.url WHERE u.hidden=0 ORDER BY v.visit_time DESC LIMIT %1").arg(kMaxVisits)))
                    out.error = q.lastError().text();
                while (q.next())
                    if (const QUrl u(q.value(0).toString()); usable(u))
                        out.visits << Visit{u, q.value(1).toString(), q.value(2).toLongLong() / 1000 - kEpoch};
            }, &out.error);
    } else {
        withCopy(path + "/places.sqlite", [&](QSqlDatabase &db) {
            QSqlQuery q(db);
            q.setForwardOnly(true);
            if (bookmarks) {
                struct Node { qint64 parent; QString title, guid; };
                QHash<qint64, Node> folders;
                q.exec("SELECT id,parent,coalesce(title,''),guid FROM moz_bookmarks WHERE type=2");
                while (q.next())
                    folders[q.value(0).toLongLong()] = {q.value(1).toLongLong(), q.value(2).toString(), q.value(3).toString()};
                if (!q.exec("SELECT b.parent,p.url,coalesce(b.title,p.title,''),b.dateAdded FROM moz_bookmarks b JOIN moz_places p ON p.id=b.fk WHERE b.type=1 ORDER BY b.parent,b.position"))
                    out.error = q.lastError().text();
                while (q.next()) {
                    const Node f = folders.value(q.value(0).toLongLong());
                    const Node above = folders.value(f.parent);
                    const QUrl u(q.value(1).toString());
                    if (!usable(u) || above.guid == "tags________") // las etiquetas son carpetas ocultas
                        continue;
                    const QString folder = f.guid == "toolbar_____" ? "" : f.guid == "menu________" ? "Menú de marcadores"
                        : f.guid == "unfiled_____" ? "Otros marcadores" : f.guid == "mobile______" ? "Del teléfono" : f.title;
                    out.marks << Mark{u, q.value(2).toString(), folder, q.value(3).toLongLong() / 1000};
                }
            }
            if (history) {
                if (!q.exec(QString("SELECT p.url,coalesce(p.title,''),v.visit_date FROM moz_historyvisits v JOIN moz_places p ON p.id=v.place_id WHERE p.hidden=0 ORDER BY v.visit_date DESC LIMIT %1").arg(kMaxVisits)))
                    out.error = q.lastError().text();
                while (q.next())
                    if (const QUrl u(q.value(0).toString()); usable(u))
                        out.visits << Visit{u, q.value(1).toString(), q.value(2).toLongLong() / 1000};
            }
        }, &out.error);
    }
    return out;
}

void Importer::run(const QVariantMap &source, bool bookmarks, bool history)
{
    if (m_busy)
        return;
    m_busy = true;
    emit busyChanged();
    QThreadPool::globalInstance()->start([this, kind = source["kind"].toString(), path = source["path"].toString(), bookmarks, history] {
        const auto haul = std::make_shared<Haul>(read(kind, path, bookmarks, history));
        QMetaObject::invokeMethod(this, [this, haul] {
            const int marks = m_bookmarks->addMany(haul->marks), visits = m_history->addMany(haul->visits);
            m_busy = false;
            emit busyChanged();
            emit finished(marks, visits, haul->error);
        });
    });
}
