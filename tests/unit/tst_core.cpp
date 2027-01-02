#include "Assistant.h"
#include "Backdrop.h"
#include "BookmarkModel.h"
#include "ExtensionStore.h"
#include "Graphics.h"
#include "ThreatList.h"
#include "SystemIntegration.h"
#include "Vault.h"
#include <QJsonArray>
#include <QJsonObject>
#include "Database.h"
#include "DefaultApps.h"
#include "DownloadManager.h"
#include "HistoryStore.h"
#include "AdBlocker.h"
#include "RequestFilter.h"
#include "Translator.h"
#include "Importer.h"
#include "QrCode.h"
#include "Sync.h"
#include <QSqlError>
#include <QThread>
#include "SessionStore.h"
#include "Settings.h"
#include "SuggestionModel.h"
#include "TabModel.h"
#include "TileModel.h"
#include "UrlTools.h"
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>
#include "Background.h"

class CoreTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_dir;
    QString path(const QString &n) { return m_dir.filePath(n); }

private slots:
    void pageText()
    {
        QTemporaryDir dir;
        Database db(dir.filePath("t.db"));
        HistoryStore h(&db);
        HistoryModel::setStore(&h);
        const QUrl a("https://a.test/uno"), b("https://b.test/dos");
        h.addVisit(a, "Receta");
        h.addVisit(a, "Receta");
        h.addVisit(b, "Otra cosa");
        h.setText(a, "El secreto de la abuela es ponerle un poco de <b>orégano</b> fresco a la salsa, al final de todo.");
        h.setText(b, "corto");
        QCOMPARE(h.textCount(), 1);
        HistoryModel m;
        m.setQuery("salsa oreg");
        QCOMPARE(m.count(), 1); // dos visitas, una sola página; sin acento y a medio escribir
        const QString excerpt = m.data(m.index(0), HistoryModel::Excerpt).toString();
        QVERIFY(excerpt.contains("<b>salsa</b>"));
        QVERIFY(excerpt.contains("&lt;b&gt;")); // lo que traía la página no se interpreta
        m.setQuery("receta");
        QCOMPARE(m.count(), 1);
        m.setQuery("salsa \" OR * (");
        QVERIFY(m.count() <= 1);
        m.setQuery("salsa");
        m.remove(0);
        QCOMPARE(h.textCount(), 0); // el texto se va con la dirección
        h.addVisit(a, "Receta");
        h.setText(a, "El secreto de la abuela es ponerle un poco de orégano fresco a la salsa, al final de todo.");
        h.forgetTexts("a.test");
        QCOMPARE(h.textOf(a), QString());
        h.setText(a, "El secreto de la abuela es ponerle un poco de orégano fresco a la salsa, al final de todo.");
        h.clearSince(0);
        QCOMPARE(h.textCount(), 0);
        auto q = db.query("SELECT count(*) FROM page_text WHERE page_text MATCH 'salsa'");
        QVERIFY(q.next());
        QCOMPARE(q.value(0).toInt(), 0);
    }

    void courtesy()
    {
        using B = Background;
        QCOMPARE(B::decide(1000, 9, true, "auto"), B::InUse);   // un cambio de ventana no cuenta
        QCOMPARE(B::decide(8000, 9, true, "auto"), B::Behind);
        QCOMPARE(B::decide(60000, 0, false, "auto"), B::Behind); // el equipo está tranquilo
        QCOMPARE(B::decide(60000, 1, false, "auto"), B::Behind); // un pico suelto tampoco
        QCOMPARE(B::decide(60000, 2, false, "auto"), B::Yield);
        QCOMPARE(B::decide(60000, 0, true, "auto"), B::Yield);
        QCOMPARE(B::decide(60000, 0, false, "always"), B::Yield);
        QCOMPARE(B::decide(60000, 9, true, "never"), B::InUse);
        QVERIFY(B::busy({35, 0, 8000, 16000, false}));
        QVERIFY(B::busy({0, 1.4, 8000, 16000, false})); // un juego en una PC de muchos núcleos no deja a nadie esperando
        QVERIFY(B::busy({0, 0, 800, 8000, false}));
        QVERIFY(!B::busy({5, 0.3, 8000, 16000, false}));
    }

    void address_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("expected"); // vacío: es una búsqueda
        const QList<QPair<QString, QString>> rows{
            {"wikipedia.org", "https://wikipedia.org"}, {"https://a.b/c?d=1", "https://a.b/c?d=1"},
            {"localhost:3000", "http://localhost:3000"}, {"192.168.0.1", "http://192.168.0.1"},
            {"127.0.0.1:8080/x", "http://127.0.0.1:8080/x"}, {"nas:8080", "http://nas:8080"},
            {"router.local", "http://router.local"}, {"ñandú.com.ar", "https://ñandú.com.ar"},
            {"example.com/a b", ""}, {"hola mundo", ""}, {"3.14", ""}, {"c++", ""}, {"¿qué es rust?", ""},
            {"yo@correo.com", ""}, {"?wikipedia.org", ""}, {"bandyt:historial", "bandyt:historial"},
            {"javascript:alert(1)", ""}, {"", ""}};
        for (const auto &r : rows)
            QTest::newRow(qPrintable(r.first.isEmpty() ? "vacío" : r.first)) << r.first << r.second;
    }
    void address()
    {
        QFETCH(QString, text);
        QFETCH(QString, expected);
        QCOMPARE(UrlTools::asAddress(text).toString(), expected);
    }

    void searchIsEncoded()
    {
        Settings s(path("s1.ini"));
        UrlTools u(&s);
        QCOMPARE(u.resolve("c++ & más 100%").toEncoded(), QByteArray("https://duckduckgo.com/?q=c%2B%2B%20%26%20m%C3%A1s%20100%25"));
        s.set("searchEngine", "custom");
        s.set("customSearch", "javascript:%s");
        QVERIFY(u.searchUrl("x").toString().startsWith("https://duckduckgo.com"));
        s.set("customSearch", "https://ej.com/b?t=%s");
        QCOMPARE(u.searchUrl("a b").toEncoded(), QByteArray("https://ej.com/b?t=a%20b"));
    }

    void settingsPersistAndCoerce()
    {
        {
            Settings s(path("s2.ini"));
            s.set("freezeAfterSec", 20);
            s.set("theme", "dark");
            s.set("suspendExceptions", QStringList{"a.com"});
            s.set("desconocida", 1);
            QVERIFY(!s.contains("desconocida"));
        }
        Settings s(path("s2.ini"));
        QCOMPARE(s.get("freezeAfterSec").toInt(), 20);
        QCOMPARE(s.get("freezeAfterSec").metaType().id(), int(QMetaType::Int));
        QCOMPARE(s.get("suspendExceptions").toStringList(), QStringList{"a.com"});
        s.resetAll();
        QCOMPARE(s.get("theme").toString(), "system");
    }

    void history()
    {
        Database db(path("h.db"));
        HistoryStore h(&db);
        HistoryModel::setStore(&h);
        for (int i = 0; i < 200; ++i)
            h.addVisit(QUrl(QString("https://sitio%1.com/").arg(i % 150)), "Página " + QString::number(i));
        h.addVisit(QUrl("bandyt:inicio"), "no");
        h.addVisit(QUrl("https://x.com/"), "100%_real");
        HistoryModel m;
        m.reload();
        while (m.canFetchMore({}))
            m.fetchMore({});
        QCOMPARE(m.count(), 201);
        QCOMPARE(m.data(m.index(0), HistoryModel::Title).toString(), "100%_real");
        QCOMPARE(m.data(m.index(0), HistoryModel::Day).toString(), "Hoy");
        m.setQuery("100%_");
        QCOMPARE(m.count(), 1);
        m.remove(0);
        QCOMPARE(m.count(), 0);
        QCOMPARE(h.topSites(5).size(), 5);
        h.clearSince(QDateTime::currentMSecsSinceEpoch() + 1000);
        m.setQuery("");
        QVERIFY(m.count() > 0);
        h.clearSince(0);
        QCOMPARE(m.count(), 0);
    }

    void bookmarks()
    {
        Database db(path("b.db"));
        BookmarkStore b(&db);
        BookmarkModel::setStore(&b);
        BookmarkModel bar;
        const qint64 one = b.add(QUrl("https://uno.com"), "Uno <1> & \"x\"");
        QCOMPARE(b.add(QUrl("https://uno.com"), "Repetido"), one);
        b.add(QUrl("https://dos.com"), "Dos");
        b.add(QUrl("https://tres.com"), "Tres", "Trabajo");
        QCOMPARE(bar.count(), 2);
        b.move(one, 1);
        QCOMPARE(bar.data(bar.index(1), BookmarkModel::Url).toString(), "https://uno.com");
        QCOMPARE(b.folders(), QStringList{"Trabajo"});
        QVERIFY(!b.update(one, "x", "no es una dirección", ""));
        const QUrl file = QUrl::fromLocalFile(path("m.html"));
        QVERIFY(b.exportHtml(file));

        Database db2(path("b2.db"));
        BookmarkStore c(&db2);
        QCOMPARE(c.importHtml(file), 3);
        QCOMPARE(c.importHtml(file), 0);
        QCOMPARE(c.entry(c.idFor(QUrl("https://uno.com")))["title"].toString(), "Uno <1> & \"x\"");
        QCOMPARE(c.entry(c.idFor(QUrl("https://uno.com")))["folder"].toString(), "");
        QCOMPARE(c.entry(c.idFor(QUrl("https://tres.com")))["folder"].toString(), "Trabajo");
    }

    void tabsOrderAndClosing()
    {
        TabModel t;
        const int a = t.add(QUrl("https://a.com")), b = t.add(QUrl("https://b.com"));
        const int child = t.add(QUrl("https://c.com"), {{"openerId", a}, {"background", true}});
        const int child2 = t.add(QUrl("https://d.com"), {{"openerId", a}, {"background", true}});
        QCOMPARE(t.currentId(), b);
        QCOMPARE(t.indexOf(child), 1);
        QCOMPARE(t.indexOf(child2), 2);
        t.setPinned(b, true);
        QCOMPARE(t.indexOf(b), 0);
        t.move(0, 3); // una fijada no pasa detrás de las comunes
        QCOMPARE(t.indexOf(b), 0);
        t.move(t.indexOf(a), 0);
        QCOMPARE(t.indexOf(a), 1);
        t.activate(child);
        t.close(child);
        QCOMPARE(t.currentId(), a); // vuelve a quien la abrió
        QVERIFY(t.canReopen());
        const int again = t.reopenClosed();
        QCOMPARE(t.get(again, "url").toUrl(), QUrl("https://c.com"));
        t.closeOthers(a);
        QCOMPARE(t.count(), 2); // queda la fijada
        QSignalSpy emptied(&t, &TabModel::emptied);
        t.close(a);
        t.close(b);
        QCOMPARE(emptied.count(), 1);
        QCOMPARE(t.currentId(), 0);
    }

    void suspension()
    {
        TabModel t;
        const auto open = [&](const char *u) { const int id = t.add(QUrl(u)); t.set(id, "life", Tab::Active); return id; };
        const int old = open("https://vieja.com"), audio = open("https://musica.com"), pin = open("https://fija.com"),
                  safe = open("https://mail.excepcion.com"), cur = open("https://actual.com");
        t.set(audio, "audible", true);
        t.setPinned(pin, true);
        SuspendRules r;
        r.exceptions = {"excepcion.com"};
        const qint64 now = TabModel::clockMs();
        const auto plan = [&](qint64 at) { QMap<int, int> m; for (auto &a : t.planSuspension(at, r)) m[a.id] = a.target; return m; };
        QVERIFY(plan(now + 1000).isEmpty());
        QCOMPARE(plan(now + 70'000), (QMap<int, int>{{old, Tab::Frozen}, {pin, Tab::Frozen}}));
        const auto late = plan(now + 700'000);
        QCOMPARE(late, (QMap<int, int>{{old, Tab::Discarded}, {pin, Tab::Frozen}}));
        QVERIFY(!late.contains(cur) && !late.contains(audio) && !late.contains(safe));
        r.memoryPressure = true;
        QCOMPARE(plan(now + 70'000)[old], int(Tab::Discarded));
        r.enabled = false;
        QVERIFY(plan(now + 700'000).isEmpty());
    }

    void sessionSurvives()
    {
        const QString file = path("sesion.json");
        {
            SessionStore s(file);
            TabModel t;
            s.track(&t);
            t.add(QUrl("https://a.com"), {{"title", "A"}, {"pinned", true}});
            t.add(QUrl("https://b.com"), {{"zoom", 1.5}});
            t.add(QUrl("https://c.com"), {{"background", true}});
            s.untrack(&t); // se cierra la última ventana
        }
        SessionStore s(file);
        QCOMPARE(s.savedWindows(), 1);
        TabModel t;
        QCOMPARE(s.restore(0, &t), 3);
        QCOMPARE(t.currentIndex(), 1);
        QCOMPARE(t.data(t.index(0), TabModel::Pinned).toBool(), true);
        QCOMPARE(t.data(t.index(1), TabModel::Zoom).toDouble(), 1.5);
        QCOMPARE(t.data(t.index(2), TabModel::Life).toInt(), int(Tab::Dormant));
        QFile broken(file);
        QVERIFY(broken.open(QIODevice::WriteOnly));
        broken.write("{roto");
        broken.close();
        QCOMPARE(SessionStore(file).savedWindows(), 0);
    }

    void suggestions()
    {
        Settings settings(path("s3.ini"));
        UrlTools urls(&settings);
        Database db(path("sg.db"));
        HistoryStore h(&db);
        BookmarkStore b(&db);
        SuggestionModel::setSources(&db, &urls);
        h.addVisit(QUrl("https://www.wikipedia.org/"), "Wikipedia");
        h.addVisit(QUrl("https://es.wikipedia.org/wiki/Mapache"), "Mapache");
        b.add(QUrl("https://es.wikipedia.org/wiki/Mapache"), "Mapaches");
        SuggestionModel m;
        m.search("wiki mapa");
        QCOMPARE(m.count(), 3);
        QCOMPARE(m.at(0)["kind"].toString(), "search");
        QCOMPARE(m.at(1)["kind"].toString(), "bookmark");
        QCOMPARE(m.at(2)["kind"].toString(), "assistant");
        QCOMPARE(m.completion("wiki"), "wikipedia.org");
        QCOMPARE(m.completion("mapa"), "");
    }

    void tabGroups()
    {
        TabModel t;
        const auto order = [&] { QString s; for (const Tab &x : t.tabs()) s += x.title + (x.group ? QString::number(x.group % 2 + 1) : ""); return s; };
        QList<int> id;
        for (const char *n : {"a", "b", "c", "d", "e"})
            id << t.add(QUrl("https://" + QString(n) + ".com"), {{"title", n}});
        const int g = t.createGroup(id[1], "Trabajo");
        const QString k = QString::number(g % 2 + 1);
        t.addToGroup(id[3], g);
        QCOMPARE(order(), "ab" + k + "d" + k + "ce");
        t.activate(id[1]);
        t.add(QUrl("https://h.com"), {{"title", "h"}, {"openerId", id[1]}, {"background", true}});
        QCOMPARE(order(), "ab" + k + "h" + k + "d" + k + "ce");
        t.move(t.indexOf(id[4]), 2); // soltada en el medio: entra
        QCOMPARE(t.get(id[4], "groupId").toInt(), g);
        QVERIFY(t.get(id[1], "groupFirst").toBool());
        QVERIFY(!t.get(id[4], "groupFirst").toBool());
        t.move(t.indexOf(id[3]), t.count() - 1); // arrastrada afuera: sale
        QCOMPARE(t.get(id[3], "groupId").toInt(), 0);
        t.setCollapsed(g, true); // la activa estaba adentro
        QCOMPARE(t.get(t.currentId(), "groupId").toInt(), 0);
        const int outside = t.currentId();
        t.step(1); t.step(1);
        if (t.count() == 6) QVERIFY(t.get(t.currentId(), "groupId").toInt() == 0);
        t.activate(id[1]);
        QVERIFY(!t.get(id[1], "groupCollapsed").toBool());
        t.activate(outside);
        t.setGroup(g, " Casa ", "#E0A21B");
        t.setCollapsed(g, true);
        const QString before = order();
        TabModel copy;
        QCOMPARE(copy.restore(t.toJson()), t.count());
        QCOMPARE(copy.groups().size(), 1);
        QCOMPARE(copy.groups()[0].toMap()["name"].toString(), "Casa");
        QVERIFY(copy.groups()[0].toMap()["collapsed"].toBool());
        QCOMPARE(copy.groups()[0].toMap()["size"].toInt(), 3);
        t.ungroup(id[1]);
        QCOMPARE(t.groups()[0].toMap()["size"].toInt(), 2);
        t.closeGroup(g);
        QCOMPARE(t.count(), 4);
        QVERIFY(t.groups().isEmpty());
    }

    void splitView()
    {
        TabModel t;
        QList<int> id;
        for (const char *n : {"a", "b", "c", "d"})
            id << t.add(QUrl("https://" + QString(n) + ".com"), {{"title", n}});
        t.activate(id[0]);
        t.split(id[0], id[3]);
        QCOMPARE(t.indexOf(id[3]), 1);
        QCOMPARE(t.splitId(), id[3]);
        t.activate(id[1]);
        QCOMPARE(t.splitId(), 0);
        t.activate(id[3]);
        QCOMPARE(t.splitId(), id[0]);
        // La mitad visible no se suspende, aunque no sea la activa.
        t.set(id[0], "life", Tab::Active);
        QVERIFY(t.planSuspension(TabModel::clockMs() + 9999999, {}).isEmpty());
        t.move(t.indexOf(id[2]), 1); // no se mete en el medio
        QCOMPARE(std::abs(t.indexOf(id[0]) - t.indexOf(id[3])), 1);
        TabModel copy;
        copy.restore(t.toJson());
        QVERIFY(copy.splitId() != 0);
        t.close(id[3]); // queda la otra mitad
        QCOMPARE(t.currentId(), id[0]);
        QCOMPARE(t.splitId(), 0);
    }

    void importer()
    {
        // Un perfil de Chrome y uno de Firefox armados a mano.
        const QString chrome = path("chrome"), fox = path("fox");
        QDir().mkpath(chrome + "/Default");
        QDir().mkpath(fox + "/x1.default-release");
        const auto write = [](const QString &p, const QByteArray &d) { QFile f(p); QVERIFY(f.open(QIODevice::WriteOnly)); f.write(d); };
        write(chrome + "/Default/Bookmarks", QByteArray("{\"roots\":{\"bookmark_bar\":{\"type\":\"folder\",\"children\":[{\"type\":\"url\",\"name\":\"Barra\",\"url\":\"https://a.com/\",\"date_added\":\"13350000000000000\"}, {\"type\":\"folder\",\"name\":\"Recetas\",\"children\":[{\"type\":\"url\",\"name\":\"Pan\",\"url\":\"https://pan.com/\"},{\"type\":\"url\",\"name\":\"js\",\"url\":\"javascript:void\"}]}]},\"other\":{\"children\":[{\"type\":\"url\",\"name\":\"Otro\",\"url\":\"https://otro.com/\"}]}}}"));
        const auto sql = [](const QString &p, const QStringList &all) {
            { auto db = QSqlDatabase::addDatabase("QSQLITE", "armar"); db.setDatabaseName(p); QVERIFY(db.open());
              for (const QString &s : all) { QSqlQuery q(db); QVERIFY2(q.exec(s), qPrintable(q.lastError().text())); } }
            QSqlDatabase::removeDatabase("armar");
        };
        sql(chrome + "/Default/History", {"CREATE TABLE urls(id INTEGER PRIMARY KEY,url,title,hidden)", "CREATE TABLE visits(id INTEGER PRIMARY KEY,url,visit_time)",
            "INSERT INTO urls VALUES(1,'https://a.com/','A',0),(2,'chrome://x/','X',0),(3,'https://marco.com/','M',1)",
            "INSERT INTO visits(url,visit_time) VALUES(1,13350000000000000),(1,13350000060000000),(2,13350000060000000),(3,13350000060000000)"});
        sql(fox + "/x1.default-release/places.sqlite", {"CREATE TABLE moz_places(id INTEGER PRIMARY KEY,url,title,hidden)", "CREATE TABLE moz_historyvisits(id INTEGER PRIMARY KEY,place_id,visit_date)",
            "CREATE TABLE moz_bookmarks(id INTEGER PRIMARY KEY,type,fk,parent,position,title,dateAdded,guid)",
            "INSERT INTO moz_places VALUES(1,'https://f.com/','F',0)", "INSERT INTO moz_historyvisits(place_id,visit_date) VALUES(1,1700000000000000)",
            "INSERT INTO moz_bookmarks VALUES(1,2,NULL,0,0,'','0','root________'),(2,2,NULL,1,0,'toolbar','0','toolbar_____'),(3,2,NULL,1,1,'tags','0','tags________'),"
            "(4,2,NULL,3,0,'etiqueta','0','aaaa'),(5,1,1,2,0,'Zorro','1700000000000000','bbbb'),(6,1,1,4,0,NULL,'0','cccc')"});
        const auto found = Importer::find({{"Google Chrome", "chromium", chrome}, {"Firefox", "firefox", fox}, {"No", "chromium", path("no-esta")}});
        QCOMPARE(found.size(), 2);
        Database db(path("importa.db"));
        BookmarkStore marks(&db);
        HistoryStore history(&db);
        const auto c = Importer::read("chromium", found[0].toMap()["path"].toString(), true, true);
        QVERIFY2(c.error.isEmpty(), qPrintable(c.error));
        QCOMPARE(c.marks.size(), 3);
        QCOMPARE(c.marks[1].folder, "Recetas");
        QCOMPARE(c.visits.size(), 2); // ni páginas internas ni marcos
        QCOMPARE(c.visits[0].at, 13350000060000ll - 11644473600000ll);
        QCOMPARE(marks.addMany(c.marks), 3);
        QCOMPARE(marks.addMany(c.marks), 0);
        QCOMPARE(history.addMany(c.visits), 2);
        QCOMPARE(history.addMany(c.visits), 0); // repetirla no duplica
        const auto f = Importer::read("firefox", found[1].toMap()["path"].toString(), true, true);
        QCOMPARE(f.marks.size(), 1);
        QCOMPARE(f.marks[0].folder, "");
        QCOMPARE(f.visits.size(), 1);
        QVERIFY(!Importer::read("firefox", path("no-esta"), true, true).error.isEmpty());
    }

    void syncMerge()
    {
        Database db(path("sync.db"));
        BookmarkStore store(&db);
        store.add(QUrl("https://mio.com/"), "Mío");
        store.add(QUrl("https://dos.com/"), "Viejo", "A");
        store.add(QUrl("https://borrado.com/"), "Borrado");
        store.remove(store.idFor(QUrl("https://borrado.com/")));
        const double now = double(QDateTime::currentMSecsSinceEpoch());
        const QJsonArray remote{
            QJsonObject{{"u", "https://dos.com/"}, {"t", "Nuevo"}, {"f", "B"}, {"a", now + 1}},   // más nuevo allá
            QJsonObject{{"u", "https://borrado.com/"}, {"t", "Borrado"}, {"a", now - 90000}},     // acá se borró después
            QJsonObject{{"u", "https://tel.com/"}, {"t", "Teléfono"}, {"a", now - 5000}},
            QJsonObject{{"u", "javascript:alert(1)"}, {"t", "x"}, {"a", now}}};
        QThread::msleep(5);
        const QJsonArray out = Sync::merge(&store, remote, 0);
        QCOMPARE(store.entry(store.idFor(QUrl("https://dos.com/")))["title"].toString(), "Nuevo");
        QVERIFY(store.contains(QUrl("https://tel.com/")));
        QVERIFY(!store.contains(QUrl("https://borrado.com/")));
        QHash<QString, bool> sent;
        for (const auto &v : out) sent[v.toObject()["u"].toString()] = v.toObject()["d"].toBool();
        QCOMPARE(sent, (QHash<QString, bool>{{"https://mio.com/", false}, {"https://borrado.com/", true}}));
        // Borrado en el teléfono.
        Sync::merge(&store, {QJsonObject{{"u", "https://mio.com/"}, {"d", true}, {"a", now + 4}}}, 0);
        QVERIFY(!store.contains(QUrl("https://mio.com/")));
        // Volver a mandar lo mismo no cambia nada.
        const int revision = store.revision();
        Sync::merge(&store, {QJsonObject{{"u", "https://mio.com/"}, {"d", true}, {"a", now + 4}}}, 0);
        QCOMPARE(store.revision(), revision);
    }

    void qr()
    {
        const auto q = qrCode("http://192.168.100.123:47821/#" + QByteArray(43, 'A'));
        QCOMPARE(q.size(), 37);
        QVERIFY(q[0].startsWith("1111111"));
        QVERIFY(qrCode(QByteArray(300, 'x')).isEmpty());
    }

    void filter()
    {
        QVERIFY(RequestFilter::sameSite("cdn.diario.com.ar", "www.diario.com.ar"));
        QVERIFY(!RequestFilter::sameSite("otro.com.ar", "diario.com.ar"));
        const auto f = AdFilter::compile({
            "! nota\n||ads.com^\n||mide.net^$third-party\n/banner/*/aviso.$image\n|https://x.org/a|\n||cdn.com/ad^$script,domain=diario.com|~foro.diario.com\n"
            "@@||ads.com/vital.js\n@@||amigo.com^$document\n##.ad-box\n##div[data-ad]\ndiario.com##.propio\n~blog.com##.resto > a\nlibre.com#@#.ad-box\n"
            "@@||quieto.com^$generichide\na.com#?#.x:-abp-has(b)\n||malo.com^$redirect=x\na.com##.x{color:red}\n"});
        const auto b = [&](const QByteArray &url, const QByteArray &page = "sitio.com", quint16 type = AdFilter::Script) {
            const QByteArray h = AdBlocker::hostOf(url);
            return f->blocks(url, h, page, type, !RequestFilter::sameSite(h, page));
        };
        QVERIFY(b("https://x.ads.com/a.js"));
        QVERIFY(!b("https://noads.com/a.js"));
        QVERIFY(!b("https://ads.com/vital.js"));
        QVERIFY(b("https://mide.net/a.js"));
        QVERIFY(!b("https://mide.net/a.js", "www.mide.net"));
        QVERIFY(b("https://s.com/banner/9/aviso.gif", "sitio.com", AdFilter::Image));
        QVERIFY(!b("https://s.com/banner/9/aviso.gif"));
        QVERIFY(b("https://x.org/a"));
        QVERIFY(!b("https://x.org/ab"));
        QVERIFY(b("https://cdn.com/ad?x", "diario.com"));
        QVERIFY(!b("https://cdn.com/ad?x", "foro.diario.com"));
        QVERIFY(!b("https://cdn.com/ad?x"));
        QVERIFY(!b("https://cdn.com/adorno", "diario.com"));
        QVERIFY(!b("https://malo.com/")); // redirigir no es bloquear: se saltea
        QVERIFY(f->page("https://amigo.com/", "amigo.com").allow);
        const auto all = [&](const QByteArray &h) { return f->selectors(h, f->page("https://" + h + "/", h)); };
        QCOMPARE(all("www.diario.com"), (QStringList{"div[data-ad]", ".resto > a", ".propio"}));
        QCOMPARE(all("blog.com"), QStringList{"div[data-ad]"});
        QCOMPARE(all("quieto.com"), QStringList{});
        QCOMPARE(f->present({".ad-box", ".nota"}, "diario.com", {}), QStringList{".ad-box"});
        QCOMPARE(f->present({".ad-box"}, "libre.com", {}), QStringList{});
        QCOMPARE(AdBlocker::hostOf("https://u:p@a.com:8080/x"), QByteArray("a.com"));
        // Basura: no tiene que caerse.
        AdFilter::compile({"||\n@@\n$\n|\n##\n#@#\n*$\n^$domain=\n||^$domain=|\n$$$\n|||\n,,##x\n@@$document\n" + QByteArray(3000, 'a') + "\n"});
    }

    void adExceptions()
    {
        AdBlocker a(path("bloqueo"), ":/no-existe");
        a.setExceptions({"diario.com"});
        QVERIFY(a.excepted("www.diario.com"));
        QVERIFY(!a.excepted("otrodiario.com"));
        QVERIFY(!a.filter());
        a.setOwnRules("||ads.com^\n");
        a.setEnabled(true);
        QTRY_VERIFY(a.filter() && a.count() == 1);
        QCOMPARE(a.holes("https://b.com/", {"https://ads.com/x", "https://c.com/"}), QStringList{"https://ads.com/x"});
        QCOMPARE(a.holes("https://diario.com/", {"https://ads.com/x"}), QStringList{});
        a.setEnabled(false);
        QVERIFY(!a.filter());
    }

    void translatorPairs()
    {
        QCOMPARE(Translator::pairs("en", "es"), QStringList{"en-es"});
        QCOMPARE(Translator::pairs("fr", "es"), (QStringList{"fr-en", "en-es"}));
        const QJsonObject r = QJsonDocument::fromJson(R"({"models":{"en-es":[{"architecture":"tiny","releaseStatus":"Release"},
            {"architecture":"base-memory","releaseStatus":"Release"},{"architecture":"base","releaseStatus":null}],"ja-en":[{"architecture":"base-memory","releaseStatus":"Release Android"}]}})").object();
        QCOMPARE(Translator::pick(r, "en-es")["architecture"].toString(), "base-memory");
        QVERIFY(Translator::pick(r, "ja-en").isEmpty());
        QCOMPARE(Translator::name("es"), "Español");
    }

    void vault()
    {
        Database db(path("v.db"));
        const QByteArray key(32, 'k');
        int asked = 0;
        Vault v(&db, [&](QString *) { ++asked; return key; });
        QCOMPARE(asked, 0); // la clave no se pide hasta que hace falta
        QVERIFY(v.save("https://a.com", "ana", "ñandú 123"));
        QCOMPARE(v.compare("https://a.com", "ana", "ñandú 123"), "same");
        QCOMPARE(v.compare("https://a.com", "ana", "otra"), "changed");
        QCOMPARE(v.compare("https://a.com", "leo", "x"), "new");
        QCOMPARE(v.password(v.loginsFor("https://a.com")[0].toMap()["id"].toLongLong()), "ñandú 123");
        QVERIFY(v.loginsFor("https://b.com").isEmpty());
        // Una fila movida a otro sitio no se abre.
        db.query("UPDATE logins SET origin='https://malo.com'");
        QCOMPARE(v.password(v.loginsFor("https://malo.com")[0].toMap()["id"].toLongLong()), "");
        bool ok = true;
        QByteArray sealed = Vault::seal(key, "hola", "x");
        QVERIFY(sealed != Vault::seal(key, "hola", "x"));
        QCOMPARE(Vault::open(key, sealed, "x", &ok), "hola");
        QVERIFY(ok);
        sealed[14] = char(sealed[14] ^ 1);
        Vault::open(key, sealed, "x", &ok);
        QVERIFY(!ok);
        v.neverFor("https://n.com");
        QCOMPARE(v.compare("https://n.com", "a", "b"), "never");
        Vault locked(&db, [](QString *e) { *e = "cerrado"; return QByteArray(); });
        QVERIFY(!locked.save("https://z.com", "a", "b"));
        QCOMPARE(locked.error(), "cerrado");
        QCOMPARE(Vault::generate().size(), 20);
        QVERIFY(Vault::generate() != Vault::generate());
    }

    void passwordCsv()
    {
        Database db(path("c.db"));
        Vault v(&db, [](QString *) { return QByteArray(32, 'k'); });
        QFile f(path("claves.csv"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("name,url,username,password,note\nGit,https://git.com/login,ana,\"a,\"\"b\"\"\",\r\nMala,ftp://x,a,b,\nOtra,https://dos.com,ana,\"a,\"\"b\"\"\",\n");
        f.close();
        QCOMPARE(v.importCsv(QUrl::fromLocalFile(f.fileName())), 2);
        QCOMPARE(v.password(v.loginsFor("https://git.com")[0].toMap()["id"].toLongLong()), "a,\"b\"");
        QCOMPARE(v.review()["reused"].toInt(), 2);
        QCOMPARE(v.review()["weak"].toInt(), 2);
    }

    void threats()
    {
        ThreatList t(m_dir.path());
        QCOMPARE(t.load("! nota\n||malo.com^\n||1.2.3.4^\notro.net\n||malo.com^\n<html>\n||*.raro^\n"), 3);
        t.setEnabled(true);
        t.load("||malo.com^\n||1.2.3.4^\n");
        QVERIFY(t.matches("malo.com") && t.matches("login.MALO.com") && t.matches("1.2.3.4"));
        QVERIFY(!t.matches("nomalo.com") && !t.matches("com") && !t.matches("11.2.3.4"));
        t.setEnabled(false);
        QVERIFY(!t.matches("malo.com"));
    }

    void hosts()
    {
        for (const char *h : {"localhost", "nas", "192.168.1.1", "10.0.0.2", "router.lan", "127.0.0.1"})
            QVERIFY2(UrlTools::isLocalHost(h), h);
        for (const char *h : {"ejemplo.com", "8.8.8.8", "lan.com"})
            QVERIFY2(!UrlTools::isLocalHost(h), h);
        QCOMPARE(UrlTools::safeHost("ñandú.com.ar"), "ñandú.com.ar");
        QVERIFY(UrlTools::safeHost("\u0430pple.com").startsWith("xn--"));  // а cirílica
        QVERIFY(UrlTools::safeHost("\u0430\u0440\u0440\u04cf\u0435.com").startsWith("xn--"));
        QCOMPARE(UrlTools::safeHost("пример.рф"), "пример.рф");
        QCOMPARE(UrlTools::safeHost("例え.jp"), "例え.jp");
    }

    void graphics()
    {
        const auto put = [&](const QString &f, const QByteArray &d) { QDir().mkpath(QFileInfo(path(f)).path()); QFile x(path(f)); QVERIFY(x.open(QIODevice::WriteOnly)); x.write(d); };
        put("drm/card0/device/vendor", "0x8086\n");
        put("drm/card1/device/vendor", "0x1002\n");
        put("drm/card1/device/mem_info_vram_total", "8589934592\n");
        auto c = Graphics::detect(path("drm"), path("nada"));
        QVERIFY(c.vendor == "AMD" && c.dedicated && c.vramMb == 8192); // prefiere la dedicada
        QCOMPARE(Graphics::choose("auto", c, 0), "performance");
        QCOMPARE(Graphics::choose("auto", c, 1), "compatible");
        put("drm/card1/device/vendor", "0x10de\n");
        put("gpus/0000/information", "Model: \t NVIDIA GeForce RTX 4070\nIRQ: 1\n");
        c = Graphics::detect(path("drm"), path("gpus"));
        QVERIFY(c.dedicated && c.name == "NVIDIA GeForce RTX 4070");
        QCOMPARE(Graphics::choose("auto", Graphics::detect(path("nada"), path("nada")), 0), "balanced");
    }

    void riskyDownloads()
    {
        QVERIFY(DownloadManager::isRisky("a.EXE") && DownloadManager::isRisky("b.deb") && DownloadManager::isRisky("c.sh"));
        QVERIFY(!DownloadManager::isRisky("a.pdf") && !DownloadManager::isRisky("b.zip") && !DownloadManager::isRisky("exe"));
    }

    void extensions()
    {
        const QString id = "abcdefghijklmnopabcdefghijklmnop";
        QCOMPARE(ExtensionStore::idFrom("https://chromewebstore.google.com/detail/nombre/" + id + "?hl=es"), id);
        QCOMPARE(ExtensionStore::idFrom("https://ejemplo.com/"), "");
        QString error;
        QVERIFY(ExtensionStore::unpackCrx("Cr24basura", id, &error).isEmpty() && !error.isEmpty());
        QCOMPARE(ExtensionStore::describeAccess({{"host_permissions", QJsonArray{"<all_urls>"}}, {"permissions", QJsonArray{"storage", "tabs"}}}).size(), 2);
    }

    void assistantRenders()
    {
        const QString html = AssistantChat::render("**hola** <img src=x> ![y](http://malo.test/y.png)");
        QVERIFY(html.contains("hola"));
        QVERIFY(!html.contains("<img"));
    }

    void searchPagesAreRecognized()
    {
        Settings settings(path("buscar.ini"));
        const UrlTools urls(&settings);
        QCOMPARE(urls.searchedText(QUrl("https://duckduckgo.com/?q=cerro+azul%20alto&ia=web")), "cerro azul alto");
        QCOMPARE(urls.searchedText(QUrl("https://www.google.com.ar/search?q=c%2B%2B&sca=1")), "c++");
        QVERIFY(urls.searchedText(QUrl("https://www.google.com/search?q=gato&udm=2")).isEmpty());
        QVERIFY(urls.searchedText(QUrl("https://www.google.com.malo.test/search?q=gato")).isEmpty());
        QVERIFY(urls.searchedText(QUrl("https://duckduckgo.com/settings?q=gato")).isEmpty());
    }

    void citationsLinkToTheirSource()
    {
        const QVariantList sources{QVariantMap{{"url", "https://a.test/x"}}, QVariantMap{{"url", "javascript:1"}}};
        const QString html = AssistantChat::render("Mide 5 [1] y 6 [2].", sources);
        QVERIFY(html.contains("href=\"https://a.test/x\""));
        QVERIFY(!html.contains("javascript"));
    }

    void masterPasswordWithoutKeyring()
    {
        Database db(path("maestra.db"));
        const auto none = [](QString *e) { *e = "sin llavero"; return QByteArray(); };
        {
            Vault v(&db, none, path("maestra.json"));
            QVERIFY(!v.unlock());
            QCOMPARE(v.master(), "create");
            QVERIFY(!v.useMaster("corta"));
            QVERIFY(v.useMaster("una clave larga"));
            QVERIFY(v.save("https://a.test", "ana", "secreta"));
        }
        Vault v(&db, none, path("maestra.json"));
        QVERIFY(!v.unlock());
        QCOMPARE(v.master(), "enter");
        QVERIFY(!v.useMaster("otra clave larga"));
        QVERIFY(v.useMaster("una clave larga"));
        QCOMPARE(v.password(v.loginsFor("https://a.test").first().toMap()["id"].toLongLong()), "secreta");
        QFile f(path("maestra.json"));
        QVERIFY(f.open(QIODevice::ReadOnly) && !f.readAll().contains("larga"));
    }

    void masterIsNotOfferedOverKeyringPasswords()
    {
        Database db(path("llavero.db"));
        const QByteArray key(32, 'k');
        { Vault v(&db, [&](QString *) { return key; }, path("no.json")); QVERIFY(v.save("https://a.test", "ana", "x")); }
        Vault v(&db, [](QString *e) { *e = "bloqueado"; return QByteArray(); }, path("no.json"));
        QVERIFY(!v.unlock());
        QCOMPARE(v.master(), "");
        QCOMPARE(v.compare("https://a.test", "ana", "y"), "same");
    }

    void encryptedBackupTravels()
    {
        Database a(path("a.db")), b(path("b.db"));
        Vault from(&a, [](QString *) { return QByteArray(32, 'a'); }), to(&b, [](QString *) { return QByteArray(32, 'b'); });
        QVERIFY(from.save("https://a.test", "ana", "secreta"));
        a.query("INSERT INTO bookmarks(url,title,created) VALUES('https://b.test/','Be',1)");
        const QUrl file = QUrl::fromLocalFile(path("copia.bandyt"));
        QVERIFY(!from.exportBackup(file, "corta"));
        QVERIFY(from.exportBackup(file, "frase bien larga"));
        QVERIFY(to.importBackup(file, "frase equivocada").isEmpty());
        const auto r = to.importBackup(file, "frase bien larga");
        QCOMPARE(r["passwords"].toInt(), 1);
        QCOMPARE(r["bookmarks"].toList().first().toMap()["title"].toString(), "Be");
        QCOMPARE(to.password(to.loginsFor("https://a.test").first().toMap()["id"].toLongLong()), "secreta");
        QFile f(file.toLocalFile());
        QVERIFY(f.open(QIODevice::ReadOnly) && !f.readAll().contains("secreta"));
    }

    void printRanges()
    {
        for (const char *good : {"", "1", "1-3, 5", "2,4-9"})
            QVERIFY2(SystemIntegration::validPages(good), good);
        for (const char *bad : {"a", "1-", "-o x", "1;2", "1 2"})
            QVERIFY2(!SystemIntegration::validPages(bad), bad);
    }

    void googleGetsTheRealAgent()
    {
        QVERIFY(RequestFilter::needsRealAgent("accounts.google.com"));
        QVERIFY(!RequestFilter::needsRealAgent("google.com"));
        QVERIFY(!RequestFilter::needsRealAgent("accounts.google.com.malo.test"));
    }

    void wallpaperConfig()
    {
        QCOMPARE(Wallpaper::cosmicPath("(output: \"all\", source: Path(\"/usr/share/backgrounds/a b.jpg\"), filter_by_theme: true)"), "/usr/share/backgrounds/a b.jpg");
        QCOMPARE(Wallpaper::cosmicPath("[(\"DP-1\", Path(\"/x/uno.png\"))]"), "/x/uno.png");
        QVERIFY(Wallpaper::cosmicPath("(source: Color(Single((0.1, 0.2, 0.3))))").isEmpty());
    }

    void wallpaperStaysReadable()
    {
        QImage white(400, 300, QImage::Format_RGB32), black = white;
        white.fill(Qt::white);
        black.fill(Qt::black);
        QVERIFY(Wallpaper::soften(white, true).pixelColor(40, 5).lightnessF() <= 0.47);
        QVERIFY(Wallpaper::soften(black, false).pixelColor(40, 5).lightnessF() >= 0.7);
    }

    void downloadNames()
    {
        QCOMPARE(DownloadManager::safeName("../../etc/passwd"), "passwd");
        QCOMPARE(DownloadManager::safeName("..."), "descarga");
        QCOMPARE(DownloadManager::safeName("a:b?.txt"), "a_b_.txt");
        QFile f(path("x.tar.gz"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        QCOMPARE(QFileInfo(DownloadManager::freePath(m_dir.path(), "x.tar.gz")).fileName(), "x (1).tar.gz");
        QCOMPARE(QFileInfo(DownloadManager::freePath(m_dir.path(), "x.tar.gz", {path("x (1).tar.gz")})).fileName(), "x (2).tar.gz");
    }

    void defaultApps()
    {
        const QString app = "bandyt.desktop";
        // Un archivo nuevo, y uno ajeno con comentarios, otros programas y Bandyt quitado a mano.
        const QString fresh = DefaultApps::assigned({}, {"application/pdf"}, app);
        QCOMPARE(fresh, QString("[Default Applications]\napplication/pdf=bandyt.desktop\n\n[Added Associations]\napplication/pdf=bandyt.desktop;\n"));
        QCOMPARE(DefaultApps::assigned(fresh, {"application/pdf"}, app), fresh);
        const QString old = "# mio\n[Added Associations]\nimage/png=gimp.desktop;eog.desktop;\n\n[Default Applications]\nimage/png=eog.desktop\ntext/plain=gedit.desktop\n\n"
                            "[Removed Associations]\nimage/png=bandyt.desktop;otro.desktop;\n";
        const QString now = DefaultApps::assigned(old, {"image/png", "image/gif"}, app);
        QCOMPARE(now, QString("# mio\n[Added Associations]\nimage/png=bandyt.desktop;gimp.desktop;eog.desktop;\nimage/gif=bandyt.desktop;\n\n[Default Applications]\nimage/png=bandyt.desktop\n"
                              "text/plain=gedit.desktop\nimage/gif=bandyt.desktop\n\n[Removed Associations]\nimage/png=otro.desktop;\n"));
        QCOMPARE(DefaultApps::assignee(now, "image/png"), app);
        QCOMPARE(DefaultApps::assignee(now, "text/plain"), QString("gedit.desktop"));
        QVERIFY(DefaultApps::assignee(now, "image/webp").isEmpty());
        // El acceso del menú: solo cambia la lista de tipos del programa.
        const QString entry = DefaultApps::refreshedEntry("[Desktop Entry]\nName=Bandyt\nMimeType=text/html;\n\n[Desktop Action a]\nMimeType=no;\n");
        QVERIFY(entry.contains("application/pdf;") && entry.contains("x-scheme-handler/mailto;") && entry.contains("\nMimeType=no;\n"));
        QCOMPARE(DefaultApps::refreshedEntry(entry), entry);
        // Los dos accesos que se instalan declaran lo mismo que el programa.
        for (const char *path : {"/scripts/instalar.sh", "/instaladores/linux/bandyt.desktop"}) {
            QFile f(QFileInfo(__FILE__).absolutePath() + "/../.." + path);
            QVERIFY(f.open(QIODevice::ReadOnly | QIODevice::Text));
            QVERIFY2(f.readAll().contains(("MimeType=" + DefaultApps::allTypes().join(';') + ";\n").toUtf8()), path);
        }
    }
    void mail()
    {
        QCOMPARE(UrlTools::mailUrl("mailto:ana@x.com?subject=Hola%20%26%20chau&body=a%0Ab&cc=b@x.com", "gmail").toEncoded(),
                 QByteArray("https://mail.google.com/mail/?view=cm&fs=1&to=ana%40x.com&cc=b%40x.com&body=a%0Ab&su=Hola%20%26%20chau"));
        QCOMPARE(UrlTools::mailUrl("MAILTO:?to=a@x.com", "outlook").toEncoded(), QByteArray("https://outlook.live.com/mail/0/deeplink/compose?to=a%40x.com"));
        QVERIFY(UrlTools::mailUrl("https://x.com", "gmail").isEmpty());
    }
};

QTEST_GUILESS_MAIN(CoreTest)
#include "tst_core.moc"
