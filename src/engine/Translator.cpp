#include "Translator.h"
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJSEngine>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSaveFile>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineSettings>
#include <QWebEngineUrlRequestJob>
#include <QWebEngineUrlScheme>
#include <QWebEngineUrlSchemeHandler>
#include <functional>

static const QByteArray kScheme = "bandyt-traductor";
static const QString kRegistry = "https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/db/models.json";

// Sirve los archivos del traductor y los modelos, solo al perfil del traductor.
class TranslatorFiles : public QWebEngineUrlSchemeHandler
{
public:
    TranslatorFiles(const QString &dir, QObject *parent) : QWebEngineUrlSchemeHandler(parent), m_dir(dir) {}
    void requestStarted(QWebEngineUrlRequestJob *job) override
    {
        static const QRegularExpression app("^/([a-z-]+\\.(html|js|wasm))$"), model("^/modelos/([a-z_]+-[a-z_]+)/([A-Za-z]+)$");
        const QString path = job->requestUrl().path();
        QByteArray type = "application/octet-stream";
        QFile *f = nullptr;
        if (const auto m = app.match(path); m.hasMatch()) {
            f = new QFile(":/bandyt/traductor/" + m.captured(1), job);
            type = m.captured(2) == "js" ? "text/javascript" : m.captured(2) == "wasm" ? "application/wasm" : "text/html";
        } else if (const auto n = model.match(path); n.hasMatch()) {
            f = new QFile(m_dir + '/' + n.captured(1) + '/' + n.captured(2) + ".gz", job);
        }
        if (!f || !f->open(QIODevice::ReadOnly))
            return job->fail(QWebEngineUrlRequestJob::UrlNotFound);
        job->reply(type, f);
    }

private:
    QString m_dir;
};

class TranslatorPage : public QWebEnginePage
{
public:
    std::function<void(const QJsonObject &)> heard;
    using QWebEnginePage::QWebEnginePage;

protected:
    void javaScriptConsoleMessage(JavaScriptConsoleMessageLevel, const QString &message, int, const QString &) override
    {
        if (message.startsWith("bandyt:"))
            heard(QJsonDocument::fromJson(message.mid(7).toUtf8()).object());
    }
};

void Translator::registerScheme()
{
    QWebEngineUrlScheme s(kScheme);
    s.setSyntax(QWebEngineUrlScheme::Syntax::Host);
    s.setFlags(QWebEngineUrlScheme::SecureScheme | QWebEngineUrlScheme::CorsEnabled | QWebEngineUrlScheme::FetchApiAllowed
               | QWebEngineUrlScheme::ContentSecurityPolicyIgnored);
    QWebEngineUrlScheme::registerScheme(s);
}

static const QList<std::pair<QString, QString>> kNames{
    {"es", "Español"}, {"en", "Inglés"}, {"pt", "Portugués"}, {"fr", "Francés"}, {"it", "Italiano"}, {"de", "Alemán"}, {"ar", "Árabe"}, {"bg", "Búlgaro"},
    {"ca", "Catalán"}, {"cs", "Checo"}, {"zh", "Chino"}, {"ko", "Coreano"}, {"da", "Danés"}, {"sk", "Eslovaco"}, {"sl", "Esloveno"}, {"et", "Estonio"},
    {"eu", "Euskera"}, {"fi", "Finés"}, {"gl", "Gallego"}, {"el", "Griego"}, {"he", "Hebreo"}, {"hi", "Hindi"}, {"hu", "Húngaro"}, {"id", "Indonesio"},
    {"ja", "Japonés"}, {"lv", "Letón"}, {"lt", "Lituano"}, {"nl", "Neerlandés"}, {"no", "Noruego"}, {"fa", "Persa"}, {"pl", "Polaco"}, {"ro", "Rumano"},
    {"ru", "Ruso"}, {"sv", "Sueco"}, {"tr", "Turco"}, {"uk", "Ucraniano"}, {"vi", "Vietnamita"}};

QVariantList Translator::languages()
{
    QVariantList out;
    for (const auto &[code, name] : kNames)
        out << QVariantMap{{"value", code}, {"text", name}};
    return out;
}

QString Translator::name(const QString &code)
{
    for (const auto &[c, n] : kNames)
        if (c == code)
            return n;
    return {};
}

QString Translator::systemLanguage() const
{
    for (const QString &l : QLocale::system().uiLanguages())
        if (const QString c = l.section('-', 0, 0).section('_', 0, 0).toLower(); !name(c).isEmpty())
            return c;
    return "es";
}

Translator::Translator(const QString &dataDir, QObject *parent) : QObject(parent), m_dir(dataDir + "/traductor")
{
    m_idle.setSingleShot(true);
    m_idle.setInterval(qEnvironmentVariableIsSet("BANDYT_TRADUCTOR_ESPERA") ? qEnvironmentVariableIntValue("BANDYT_TRADUCTOR_ESPERA") : 30'000);
    connect(&m_idle, &QTimer::timeout, this, &Translator::stopPage);
}

Translator::~Translator()
{
    delete m_page; // antes que su perfil
    delete m_profile;
}

QStringList Translator::pairs(const QString &from, const QString &to)
{
    if (from == "en" || to == "en")
        return {from + '-' + to};
    return {from + "-en", "en-" + to}; // los modelos van siempre desde o hacia el inglés
}

QJsonObject Translator::pick(const QJsonObject &registry, const QString &pair)
{
    QJsonObject best;
    int score = 0;
    for (const auto &v : registry["models"].toObject()[pair].toArray()) {
        const QJsonObject o = v.toObject();
        const QString status = o["releaseStatus"].toString(), kind = o["architecture"].toString();
        if (status != "Release" && status != "Release Desktop")
            continue;
        if (const int s = kind == "base-memory" ? 3 : kind == "base" ? 2 : 1; s > score) {
            score = s;
            best = o;
        }
    }
    return best;
}

bool Translator::installed(const QString &from, const QString &to) const
{
    for (const QString &p : pairs(from, to))
        if (!QFile::exists(folder(p) + "/modelo.json"))
            return false;
    return true;
}

double Translator::diskMb() const
{
    qint64 total = 0;
    for (QDirIterator it(m_dir, QDir::Files, QDirIterator::Subdirectories); it.hasNext();)
        total += it.nextFileInfo().size();
    return total / 1048576.0;
}

void Translator::removeModels()
{
    fail("Se borraron los idiomas");
    stopPage();
    if (QFileInfo(m_dir).fileName() == "traductor")
        QDir(m_dir).removeRecursively();
    m_registry = {};
}

void Translator::translate(const QString &owner, const QString &from, const QString &to, const QStringList &texts, const QJSValue &done)
{
    m_jobs << Job{++m_next, owner, from, to, texts, done};
    m_idle.stop();
    advance();
}

void Translator::cancel(const QString &owner)
{
    m_jobs.removeIf([&](const Job &j) { return j.owner == owner; });
    if (m_jobs.isEmpty() && m_page)
        m_idle.start();
}

void Translator::advance()
{
    if (m_fetching || m_jobs.isEmpty())
        return;
    // Los modelos de todos los pedidos en espera, antes de despertar al proceso.
    for (const Job &j : std::as_const(m_jobs))
        if (!installed(j.from, j.to)) {
            const QStringList need = pairs(j.from, j.to);
            m_fetching = true;
            return openRegistry([this, need] {
                if (prepare(need))
                    fetchNext();
            });
        }
    if (!m_page)
        return startPage();
    if (!m_ready)
        return;
    for (Job &j : m_jobs) {
        if (j.sent)
            return; // de a uno: lo que se pide último puede cancelarse
        QJsonArray models;
        for (const QString &p : pairs(j.from, j.to)) {
            QFile f(folder(p) + "/modelo.json");
            if (f.open(QIODevice::ReadOnly))
                models << QJsonDocument::fromJson(f.readAll()).object();
        }
        const QJsonObject o{{"id", j.id}, {"models", models}, {"texts", QJsonArray::fromStringList(j.texts)}};
        j.sent = true;
        m_page->runJavaScript("ask(" + QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)) + ")");
        return;
    }
}

void Translator::openRegistry(std::function<void()> then)
{
    if (!m_registry.isEmpty())
        return then();
    setProgress(0);
    QNetworkRequest r{QUrl(qEnvironmentVariable("BANDYT_TRADUCTOR", kRegistry))};
    r.setTransferTimeout(30000);
    auto *reply = m_net.get(r);
    connect(reply, &QNetworkReply::finished, this, [this, reply, then] {
        reply->deleteLater();
        if (!m_fetching)
            return;
        m_registry = QJsonDocument::fromJson(reply->readAll()).object();
        if (m_registry["models"].toObject().isEmpty()) {
            m_registry = {};
            return fail("No se pudo descargar el idioma. Revisá la conexión");
        }
        then();
    });
}

bool Translator::prepare(const QStringList &need)
{
    m_parts.clear();
    for (const QString &p : need) {
        if (QFile::exists(folder(p) + "/modelo.json"))
            continue;
        const QJsonObject m = pick(m_registry, p), files = m["files"].toObject();
        if (files["model"].toObject()["path"].toString().isEmpty()) {
            fail("No hay traductor de " + name(p.section('-', 0, 0)).toLower() + " a " + name(p.section('-', 1)).toLower());
            return false;
        }
        // Primero el modelo, que es lo que pesa; modelo.json se escribe al final y marca que está completo.
        for (const char *n : {"model", "lexicalShortlist", "vocab", "srcVocab", "trgVocab"})
            if (const QString path = files[n].toObject()["path"].toString(); !path.isEmpty())
                m_parts << Part{p, n, QUrl(m_registry["baseUrl"].toString() + '/' + path)};
    }
    m_partsTotal = int(m_parts.size());
    return true;
}

void Translator::fetchNext()
{
    if (m_parts.isEmpty()) {
        m_fetching = false;
        setProgress(-1);
        return advance();
    }
    const Part part = m_parts.takeFirst();
    QNetworkRequest r{part.url};
    r.setTransferTimeout(60000);
    r.setRawHeader("Accept-Encoding", "identity"); // se guarda comprimido, como viene
    auto *reply = m_net.get(r);
    connect(reply, &QNetworkReply::downloadProgress, this, [this](qint64 got, qint64 total) {
        const double done = m_partsTotal - m_parts.size() - 1 + (total > 0 ? double(got) / total : 0);
        setProgress(std::min(99, int(100 * done / std::max(1, m_partsTotal))));
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, part] {
        reply->deleteLater();
        if (!m_fetching)
            return;
        const QByteArray data = reply->error() == QNetworkReply::NoError ? reply->readAll() : QByteArray();
        QSaveFile f(folder(part.pair) + '/' + part.name + ".gz");
        if (!data.startsWith("\x1f\x8b") || !QDir().mkpath(folder(part.pair)) || !f.open(QIODevice::WriteOnly) || f.write(data) != data.size() || !f.commit())
            return fail("No se pudo descargar el idioma. Revisá la conexión");
        if (m_parts.isEmpty() || m_parts.first().pair != part.pair) {
            const QJsonObject files = pick(m_registry, part.pair)["files"].toObject();
            QSaveFile done(folder(part.pair) + "/modelo.json");
            if (done.open(QIODevice::WriteOnly)) {
                done.write(QJsonDocument(QJsonObject{{"pair", part.pair}, {"from", part.pair.section('-', 0, 0)}, {"to", part.pair.section('-', 1)},
                                                     {"hash", files["model"].toObject()["uncompressedHash"]}, {"split", files.contains("srcVocab")}}).toJson());
                done.commit();
            }
        }
        fetchNext();
    });
}

void Translator::fail(const QString &message, const QString &pair)
{
    m_fetching = false;
    m_parts.clear();
    setProgress(-1);
    if (!pair.isEmpty())
        QDir(folder(pair)).removeRecursively();
    const auto jobs = std::exchange(m_jobs, {});
    for (const Job &j : jobs)
        if (j.done.isCallable())
            j.done.call({QJSValue(QJSValue::NullValue), message});
}

void Translator::startPage()
{
    m_profile = new QWebEngineProfile(); // sin nombre: nada en disco
    m_profile->setSpellCheckEnabled(false);
    m_profile->installUrlSchemeHandler(kScheme, new TranslatorFiles(m_dir, m_profile));
    auto *page = new TranslatorPage(m_profile);
    page->heard = [this](const QJsonObject &o) { heard(o); };
    page->settings()->setAttribute(QWebEngineSettings::LocalStorageEnabled, false);
    connect(page, &QWebEnginePage::renderProcessTerminated, this, [this] {
        QMetaObject::invokeMethod(this, [this] {
            stopPage();
            fail("El traductor se cerró. Probá de nuevo");
        }, Qt::QueuedConnection);
    });
    m_page = page;
    m_ready = false;
    page->load(QUrl(QString::fromLatin1(kScheme) + "://app/pagina.html"));
    emit runningChanged();
}

void Translator::stopPage()
{
    if (!m_page)
        return;
    m_idle.stop();
    m_page->disconnect(this);
    m_page->deleteLater();
    connect(m_page, &QObject::destroyed, m_profile, &QObject::deleteLater);
    m_page = nullptr;
    m_profile = nullptr;
    m_ready = false;
    emit runningChanged();
}

void Translator::heard(const QJsonObject &o)
{
    const QString type = o["type"].toString();
    if (type == "ready") {
        m_ready = true;
        advance();
    } else if (type == "done") {
        finish(o["id"].toInt(), o["texts"].toVariant().toStringList(), {});
    } else if (type == "failed") {
        finish(o["id"].toInt(), {}, "No se pudo traducir: " + o["error"].toString());
    } else if (type == "damaged") {
        fail("El idioma descargado estaba dañado y se borró. Probá de nuevo", o["pair"].toString());
    } else if (type == "broken") {
        stopPage();
        fail("No se pudo iniciar el traductor");
    }
}

void Translator::finish(int id, const QStringList &texts, const QString &error)
{
    for (qsizetype i = 0; i < m_jobs.size(); ++i)
        if (m_jobs[i].id == id) {
            const Job j = m_jobs.takeAt(i);
            if (j.done.isCallable()) {
                QJSValue list(QJSValue::NullValue);
                if (QJSEngine *e = qjsEngine(this); e && error.isEmpty())
                    list = e->toScriptValue(texts);
                j.done.call({list, error});
            }
            break;
        }
    // Un pedido cancelado a mitad de camino también libera el turno al terminar.
    if (m_jobs.isEmpty())
        m_idle.start();
    else
        advance();
}

void Translator::setProgress(int p)
{
    if (p == m_progress)
        return;
    m_progress = p;
    emit progressChanged();
}
