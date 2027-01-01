#include "Assistant.h"
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJSEngine>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTextDocument>
#include <memory>
#include <utility>
#ifdef Q_OS_LINUX
#include <csignal>
#include <sys/prctl.h>
#endif
#ifdef Q_OS_WIN
#include <windows.h>
#endif

Assistant *AssistantChat::s_assistant = nullptr;
static constexpr int kDefaultPort = 8765;     // el que usa Quickzap por su cuenta
static constexpr int kIdleMs = 10 * 60 * 1000;
static constexpr int kMaxMessage = 8000;      // límite de su API

Assistant::Assistant(const QString &dataDir, QObject *parent) : QObject(parent), m_data(dataDir + "/quickzap")
{
    const QString here = QCoreApplication::applicationDirPath();
    for (const QString &dir : {qEnvironmentVariable("BANDYT_QUICKZAP"), here + "/../../../quickzap", here + "/quickzap"})
        if (m_folder.isEmpty() && !dir.isEmpty() && QFile::exists(dir + "/quickzap/server.py"))
            m_folder = QDir(dir).canonicalPath();
#ifdef Q_OS_UNIX
    m_process.setUnixProcessParameters(QProcess::UnixProcessFlag::CloseFileDescriptors);
#endif
#ifdef Q_OS_LINUX
    // Si Bandyt se cae, Quickzap no queda encendida sola.
    m_process.setChildProcessModifier([] { prctl(PR_SET_PDEATHSIG, SIGTERM); });
#endif
    m_idle.setSingleShot(true);
    m_idle.setInterval(kIdleMs);
    connect(&m_idle, &QTimer::timeout, this, [this] {
        if (m_busy > 0 || m_webOpen)
            return m_idle.start();
        if (m_process.state() != QProcess::NotRunning)
            end();
        set(Off);
    });
    connect(&m_process, &QProcess::finished, this, [this] {
        if (m_state != Off && m_state != Failed)
            set(Off);
    });
}

Assistant::~Assistant()
{
    if (m_process.state() == QProcess::NotRunning)
        return;
    m_process.disconnect(this);
    end();
    if (!m_process.waitForFinished(1500))
        m_process.kill();
}

void Assistant::end()
{
#ifdef Q_OS_WIN
    m_process.kill(); // un programa sin ventana no recibe otro aviso. Su base es SQLite: no se rompe
#else
    m_process.terminate();
#endif
}

void Assistant::set(State s, const QString &detail)
{
    if (s == m_state && detail == m_detail)
        return;
    m_state = s;
    m_detail = detail;
    emit stateChanged();
}

QNetworkRequest Assistant::request(const QString &path) const
{
    QUrl u = m_address;
    u.setPath(path);
    QNetworkRequest r(u);
    r.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    r.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    return r;
}

void Assistant::start()
{
    if (m_state == Starting)
        return; // ya está en camino
    if (m_state != Off && m_state != Failed)
        return refresh();
    if (!available())
        return set(Failed, "No se encontró Quickzap en esta instalación.");
    set(Starting);
    touch();
    // Si el usuario ya la tiene abierta se usa esa, con sus conversaciones.
    probe(kDefaultPort, 0);
}

void Assistant::launch()
{
    QTcpServer finder;
    if (!finder.listen(QHostAddress::LocalHost))
        return set(Failed, "No hay un puerto libre.");
    const int port = finder.serverPort();
    finder.close();
    QString python;
#ifdef Q_OS_WIN
    // El del instalador. El "python" que Windows trae por defecto solo abre la tienda.
    if (const QString own = QCoreApplication::applicationDirPath() + "/python/python.exe"; QFile::exists(own))
        python = own;
#endif
    for (const char *name : {"python3", "python"})
        if (python.isEmpty())
            python = QStandardPaths::findExecutable(name);
    if (python.isEmpty())
        return set(Failed, "Quickzap necesita Python 3.9 o posterior.");
    QDir().mkpath(m_data);
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert("QUICKZAP_DATA", m_data);
    env.insert("PYTHONDONTWRITEBYTECODE", "1");
    m_process.setProcessEnvironment(env);
    m_process.setWorkingDirectory(m_folder);
    m_process.setStandardOutputFile(QProcess::nullDevice());
    m_process.setStandardErrorFile(QProcess::nullDevice());
    m_process.start(python, {"-m", "quickzap", "--port", QString::number(port), "--no-browser"});
    if (!m_process.waitForStarted(3000))
        return set(Failed, "No se pudo iniciar Quickzap.");
#ifdef Q_OS_WIN
    // Si Bandyt se cae, Windows cierra también a Quickzap.
    static const HANDLE group = [] {
        const HANDLE job = CreateJobObjectW(nullptr, nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limit{};
        limit.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limit, sizeof limit);
        return job;
    }();
    if (const HANDLE p = OpenProcess(PROCESS_SET_QUOTA | PROCESS_TERMINATE, FALSE, DWORD(m_process.processId()))) {
        AssignProcessToJobObject(group, p);
        CloseHandle(p);
    }
#endif
    probe(port, 40);
}

void Assistant::probe(int port, int triesLeft)
{
    m_address = QUrl(QString("http://127.0.0.1:%1/").arg(port));
    auto r = request("/api/settings");
    r.setTransferTimeout(1500);
    auto *reply = m_net.get(r);
    connect(reply, &QNetworkReply::finished, this, [=, this] {
        reply->deleteLater();
        const auto o = QJsonDocument::fromJson(reply->readAll()).object();
        if (reply->error() == QNetworkReply::NoError && o.contains("use_memory")) // una versión anterior no tiene memoria
            return refresh();
        if (triesLeft > 0 && m_process.state() != QProcess::NotRunning)
            QTimer::singleShot(150, this, [=, this] { probe(port, triesLeft - 1); });
        else if (port == kDefaultPort && m_process.state() == QProcess::NotRunning)
            launch();
        else
            set(Failed, "Quickzap no respondió.");
    });
}

void Assistant::refresh()
{
    if (m_address.isEmpty())
        return start();
    auto *reply = m_net.get(request("/api/status"));
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        const auto o = QJsonDocument::fromJson(reply->readAll()).object();
        if (reply->error() != QNetworkReply::NoError || o.isEmpty())
            return set(Failed, "Quickzap no respondió.");
        m_model = o["model"].toObject()["name"].toString();
        m_recommended = o["recommended"].toString();
        m_installed.clear();
        for (const auto &m : o["installed"].toArray())
            m_installed << m.toObject()["name"].toString();
        if (!o["ollama"].toObject()["running"].toBool()) {
            const bool installed = !QStandardPaths::findExecutable("ollama").isEmpty()
                || QFile::exists("/usr/local/bin/ollama") || QFile::exists("/usr/bin/ollama");
            return set(installed ? OllamaStopped : NoOllama);
        }
        set(o["model"].toObject()["installed"].toBool() ? Ready : NoModel);
        emit stateChanged(); // el modelo pudo cambiar
    });
}

void Assistant::startOllama()
{
    set(Starting);
    auto *reply = m_net.post(request("/api/setup/start-ollama"), QByteArray("{}"));
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        refresh();
    });
}

void Assistant::setDownload(int percent)
{
    if (percent == m_download)
        return;
    m_download = percent;
    emit downloadChanged();
}

void Assistant::choose(const QString &model)
{
    call("POST", "/api/models/select", {{"model", model}});
}

void Assistant::useModel(const QString &name)
{
    if (m_pull || name.isEmpty())
        return;
    if (m_installed.contains(name))
        return choose(name);
    m_pullBuffer.clear();
    setDownload(0);
    setBusy(true);
    auto r = request("/api/models/pull");
    r.setTransferTimeout(0); // son varios gigas
    m_pull = m_net.post(r, QJsonDocument(QJsonObject{{"model", name}}).toJson(QJsonDocument::Compact));
    connect(m_pull, &QNetworkReply::finished, this, [this, name] {
        auto *reply = m_pull.data();
        m_pull.clear();
        reply->deleteLater();
        QString error = reply->error() == QNetworkReply::NoError ? "La descarga se cortó. Al reintentar sigue desde donde quedó." : reply->errorString();
        for (const QByteArray &line : (m_pullBuffer + reply->readAll()).split('\n')) {
            const auto o = QJsonDocument::fromJson(line).object();
            if (o["type"] == "done")
                error.clear();
            else if (o["type"] == "error")
                error = (o["message"].toString() + " " + o["hint"].toString()).trimmed();
        }
        setBusy(false);
        setDownload(-1);
        if (error.isEmpty())
            choose(name);
        else if (reply->error() != QNetworkReply::OperationCanceledError)
            emit downloadFailed(error);
    });
    connect(m_pull, &QNetworkReply::readyRead, this, [this] {
        m_pullBuffer += m_pull->readAll();
        // Se guarda solo el final: el último aviso alcanza para saber cómo terminó.
        const qsizetype cut = m_pullBuffer.left(m_pullBuffer.lastIndexOf('\n')).lastIndexOf('\n');
        if (cut > 0)
            m_pullBuffer.remove(0, cut + 1);
        const auto o = QJsonDocument::fromJson(m_pullBuffer.left(m_pullBuffer.indexOf('\n'))).object();
        if (o["percent"].isDouble())
            setDownload(std::max(m_download, o["percent"].toInt()));
    });
}

void Assistant::cancelDownload()
{
    if (m_pull)
        m_pull->abort();
}

void Assistant::call(const QString &method, const QString &path, const QJsonObject &body, const QJSValue &done)
{
    if (m_state == Off || m_state == Starting || m_state == Failed) {
        if (done.isCallable())
            done.call({QJSValue(), "Quickzap no está encendida."});
        return;
    }
    setBusy(true);
    auto r = request(path);
    r.setTransferTimeout(0); // corroborar puede llevar minutos en un equipo sin placa de video
    auto *reply = m_net.sendCustomRequest(r, method.toLatin1(), method == "GET" || method == "DELETE" ? QByteArray() : QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply, path, done] {
        reply->deleteLater();
        setBusy(false);
        const auto o = QJsonDocument::fromJson(reply->readAll()).object();
        QString error;
        if (reply->error() != QNetworkReply::NoError)
            error = o["error"].toString("Quickzap no respondió.");
        if (path.startsWith("/api/models/"))
            refresh();
        if (auto *js = qjsEngine(this); js && done.isCallable())
            done.call({js->toScriptValue(o.toVariantMap()), error});
    });
}

void Assistant::addFile(const QUrl &file, const QJSValue &done)
{
    QFile f(file.toLocalFile());
    if (!f.open(QIODevice::ReadOnly) || f.size() > 2'000'000) {
        done.call({QJSValue(), "No se pudo leer el archivo, o pesa más de 2 MB."});
        return;
    }
    const QByteArray data = f.readAll();
    if (const auto o = QJsonDocument::fromJson(data).object(); o["format"] == "quickzap-memory")
        return call("POST", "/api/memory/import", o, done);
    const QString name = QFileInfo(f).fileName();
    call("POST", "/api/memory/documents", {{"title", name}, {"source", file.toString()}, {"text", QString::fromUtf8(data)}}, done);
}

bool Assistant::save(const QUrl &file, const QVariantMap &data)
{
    QSaveFile f(file.toLocalFile());
    return f.open(QIODevice::WriteOnly) && f.write(QJsonDocument(QJsonObject::fromVariantMap(data)).toJson()) > 0 && f.commit();
}

void Assistant::rest()
{
    if (m_state != Ready || m_busy > 0 || !m_used)
        return;
    m_used = false;
    call("POST", "/api/models/unload");
}

QObject *Assistant::relay(const QJsonObject &question, const Part &part)
{
    auto *job = new QObject(this);
    const auto fail = [job, part](const QString &text) {
        part({{"type", "error"}, {"message", text}, {"fin", true}});
        job->deleteLater();
    };
    const auto post = [this, job, part, fail, question] {
        m_used = true;
        auto r = request("/api/chat");
        r.setTransferTimeout(0);
        auto *reply = m_net.post(r, QJsonDocument(question).toJson(QJsonDocument::Compact));
        setBusy(true);
        connect(reply, &QNetworkReply::finished, this, [this, reply] { setBusy(false); reply->deleteLater(); });
        connect(job, &QObject::destroyed, reply, [reply] { if (reply->isRunning()) reply->abort(); });
        auto buffer = std::make_shared<QByteArray>();
        const auto drain = [reply, part, buffer] {
            *buffer += reply->readAll();
            for (qsizetype end; (end = buffer->indexOf('\n')) >= 0; buffer->remove(0, end + 1))
                if (const auto o = QJsonDocument::fromJson(buffer->left(end)).object(); !o.isEmpty() && o["type"] != "done")
                    part(o);
        };
        connect(reply, &QNetworkReply::readyRead, job, drain);
        connect(reply, &QNetworkReply::finished, job, [job, reply, part, buffer, drain, fail] {
            drain();
            if (reply->error() != QNetworkReply::NoError)
                return fail(QJsonDocument::fromJson(*buffer).object()["error"].toString("Se cortó la conexión con Quickzap."));
            part({{"type", "done"}, {"fin", true}});
            job->deleteLater();
        });
    };
    // Responde "no se pudo" o arranca, según en qué estado esté.
    const auto tryNow = [this, fail, post] {
        switch (m_state) {
        case Ready: post(); return true;
        case Off: case Starting: return false;
        case NoOllama: fail("Falta instalar Ollama en la PC."); return true;
        case OllamaStopped: fail("Ollama está apagado en la PC."); return true;
        case NoModel: fail("Falta descargar un modelo en la PC."); return true;
        case Failed: fail(m_detail); return true;
        }
        return true;
    };
    if (m_state == Ready) {
        QTimer::singleShot(0, job, [tryNow] { tryNow(); });
        return job;
    }
    // Encender pasa por varios estados: se escucha hasta uno definitivo.
    auto *wait = new QObject(job);
    connect(this, &Assistant::stateChanged, wait, [wait, tryNow, settled = false]() mutable {
        if (settled || !tryNow())
            return;
        settled = true;
        wait->deleteLater();
    });
    // Si ya se sabía que algo falta, el estado puede no cambiar y nadie avisa.
    if (m_state != Off && m_state != Failed && m_state != Starting)
        QTimer::singleShot(2500, wait, [tryNow] { tryNow(); });
    start();
    return job;
}

AssistantChat::AssistantChat(QObject *parent) : QAbstractListModel(parent)
{
    // Se repinta unas ocho veces por segundo, no con cada palabra que llega.
    m_paint.setSingleShot(true);
    m_paint.setInterval(120);
    connect(&m_paint, &QTimer::timeout, this, &AssistantChat::notifyLast);
    connect(s_assistant, &Assistant::stateChanged, this, [this] {
        if (m_queued.isEmpty())
            return;
        const auto s = s_assistant->state();
        if (s == Assistant::Ready)
            send();
        else if (s != Assistant::Starting && s != Assistant::Off) {
            m_queued.clear();
            finish(s == Assistant::Failed ? s_assistant->detail() : QString("Quickzap todavía no está lista para responder."));
        }
    });
}

AssistantChat::~AssistantChat()
{
    if (m_reply) {
        m_reply->disconnect(this);
        m_reply->abort();
        m_reply->deleteLater();
        s_assistant->setBusy(false);
    }
    forget();
}

void AssistantChat::forget()
{
    if (m_ephemeral && m_conversation) {
        auto *r = s_assistant->net()->deleteResource(s_assistant->request("/api/conversations/" + QString::number(m_conversation)));
        QObject::connect(r, &QNetworkReply::finished, r, &QObject::deleteLater);
    }
    m_conversation = 0;
}

QString AssistantChat::render(const QString &markdown, const QVariantList &sources)
{
    QString safe = markdown;
    safe.replace("![", "[");
    for (qsizetype i = 0; i < sources.size(); ++i)
        if (const QString url = QUrl(sources[i].toMap()["url"].toString()).toEncoded(); url.startsWith("http"))
            safe.replace(QString("[%1]").arg(i + 1), QString(" [%1](<%2>)").arg(i + 1).arg(url));
    QTextDocument doc;
    doc.setMarkdown(safe, QTextDocument::MarkdownFeatures(QTextDocument::MarkdownDialectGitHub) | QTextDocument::MarkdownNoHTML);
    return doc.toHtml();
}

void AssistantChat::ask(const QString &question, const QString &title, const QString &text)
{
    const QString q = question.trimmed().left(kMaxMessage);
    if (q.isEmpty() || busy())
        return;
    beginInsertRows({}, count(), count() + 1);
    m_rows << Row{true, q} << Row{false, {}, false, true};
    endInsertRows();
    m_queued = q;
    m_page = text.trimmed().isEmpty() ? QJsonObject() : QJsonObject{{"title", title}, {"text", text}};
    emit countChanged();
    emit busyChanged();
    if (s_assistant->state() == Assistant::Ready)
        send();
    else
        s_assistant->start();
}

void AssistantChat::askPages(const QString &question, const QVariantList &pages)
{
    if (question.trimmed().isEmpty() || busy())
        return;
    m_pages = QJsonArray::fromVariantList(pages);
    ask(question);
}

void AssistantChat::search(const QString &query, const QVariantList &results)
{
    clear();
    m_results = QJsonArray::fromVariantList(results);
    m_searching = true;
    ask(query);
}

void AssistantChat::send()
{
    QJsonObject body{{"message", m_queued}};
    if (m_conversation)
        body["conversation_id"] = m_conversation;
    if (!m_page.isEmpty())
        body["page"] = m_page;
    m_page = {};
    if (!m_pages.isEmpty())
        body["pages"] = std::exchange(m_pages, {});
    const bool searching = std::exchange(m_searching, false);
    if (searching)
        body = {{"query", m_queued}, {"results", m_results}};
    else {
        body["learn"] = !m_ephemeral; // una ventana privada no enseña ni busca
        body["can_search"] = !m_ephemeral;
        if (std::exchange(m_withResults, false))
            body["results"] = m_results;
    }
    const QString asked = m_queued;
    m_queued.clear();
    m_buffer.clear();
    auto r = s_assistant->request(searching ? "/api/search" : "/api/chat");
    m_reply = s_assistant->net()->post(r, QJsonDocument(body).toJson(QJsonDocument::Compact));
    s_assistant->setBusy(true);
    s_assistant->markUsed();
    connect(m_reply, &QNetworkReply::readyRead, this, &AssistantChat::consume);
    connect(m_reply, &QNetworkReply::finished, this, [this, asked] {
        consume();
        const auto error = m_reply->error();
        QString text;
        if (error != QNetworkReply::NoError && error != QNetworkReply::OperationCanceledError) {
            text = QJsonDocument::fromJson(m_buffer).object()["error"].toString();
            if (text.isEmpty())
                text = "Se cortó la conexión con Quickzap.";
        }
        m_reply->deleteLater();
        m_reply.clear();
        s_assistant->setBusy(false);
        if (!m_waiting.isEmpty() && text.isEmpty()) {
            m_waiting = asked;
            notifyLast();
            return emit searchNeeded(asked);
        }
        finish(text);
    });
}

void AssistantChat::consume()
{
    m_buffer += m_reply->readAll();
    qsizetype end;
    while ((end = m_buffer.indexOf('\n')) >= 0) {
        const auto o = QJsonDocument::fromJson(m_buffer.left(end)).object();
        m_buffer.remove(0, end + 1);
        const QString type = o["type"].toString();
        if (type == "meta") {
            m_conversation = o["conversation_id"].toInteger();
            m_rows.last().sources = o["used"].toArray().toVariantList();
        } else if (type == "token") {
            m_rows.last().text += o["text"].toString();
            if (!m_paint.isActive())
                m_paint.start();
        } else if (type == "search") {
            m_waiting = o["query"].toString();
        } else if (type == "learning") {
            const int fact = o["id"].toInt();
            m_rows.last().lesson = {{"id", fact}, {"status", "checking"}, {"text", "Buscando pruebas de lo que me enseñaste…"}, {"answer", o["answer"].toString()}};
            emit proofNeeded(fact, o["question"].toString() + " " + o["answer"].toString());
        } else if (type == "none") {
            emit nothingFound();
        } else if (type == "error") {
            m_rows.last().failed = true;
            m_rows.last().text += (m_rows.last().text.isEmpty() ? "" : "\n\n") + o["message"].toString();
        }
    }
}

void AssistantChat::notifyLast()
{
    if (m_rows.isEmpty())
        return;
    m_rows.last().html.clear();
    emit dataChanged(index(count() - 1), index(count() - 1));
}

void AssistantChat::finish(const QString &error)
{
    m_paint.stop();
    if (!m_rows.isEmpty() && !m_rows.last().mine) {
        Row &r = m_rows.last();
        r.working = false;
        if (!error.isEmpty()) {
            r.failed = true;
            r.text += (r.text.isEmpty() ? "" : "\n\n") + error;
        } else if (r.text.isEmpty())
            r.text = "Sin respuesta.";
        notifyLast();
    }
    emit busyChanged();
}

void AssistantChat::provide(const QVariantList &results)
{
    if (m_waiting.isEmpty())
        return;
    m_queued = std::exchange(m_waiting, {});
    m_results = QJsonArray::fromVariantList(results);
    m_withResults = true;
    notifyLast();
    send();
}

void AssistantChat::settle(int fact, const QVariantMap &lesson)
{
    for (int i = 0; i < count(); ++i)
        if (m_rows[i].lesson.value("id").toInt() == fact) {
            m_rows[i].lesson.insert(lesson);
            emit dataChanged(index(i), index(i), {Lesson});
        }
}

void AssistantChat::check(int fact, const QString &action, const QJsonObject &body)
{
    auto r = s_assistant->request(QString("/api/memory/facts/%1/%2").arg(fact).arg(action));
    r.setTransferTimeout(0);
    s_assistant->setBusy(true);
    auto *reply = s_assistant->net()->post(r, QJsonDocument(body).toJson(QJsonDocument::Compact));
    QObject::connect(reply, &QNetworkReply::finished, s_assistant, [reply] { s_assistant->setBusy(false); reply->deleteLater(); });
    connect(reply, &QNetworkReply::finished, this, [this, reply, fact] {
        const auto o = QJsonDocument::fromJson(reply->readAll()).object();
        const QString status = o["status"].toString("error");
        QStringList sites;
        for (const auto &e : o["evidence"].toArray())
            if (e.toObject()["verdict"] == (status == "disputed" ? "contradicts" : "supports"))
                sites << e.toObject()["site"].toString();
        const QString where = sites.join(" y ");
        settle(fact, {{"status", status},
                      {"text", status == "verified" ? where.isEmpty() ? QString("Aprendido, porque lo confirmaste vos") : "Aprendido. Lo confirma " + where
                             : status == "disputed" ? (where.isEmpty() ? QString("Contradice algo ya verificado") : where + " dice otra cosa") + ". No lo voy a usar"
                             : status == "error" ? QString("No se pudo comprobar")
                             : QString("No encontré pruebas en fuentes confiables. No lo voy a usar todavía")}});
    });
}

void AssistantChat::corroborate(int fact, const QVariantList &results) { check(fact, "check", {{"results", QJsonArray::fromVariantList(results)}}); }

void AssistantChat::confirm(int fact) { check(fact, "confirm", {}); }

void AssistantChat::stop()
{
    if (!m_waiting.isEmpty() && !m_reply) {
        m_waiting.clear();
        return finish();
    }
    m_waiting.clear();
    if (m_reply)
        m_reply->abort(); // Quickzap corta también la generación en Ollama
    else if (!m_queued.isEmpty()) {
        m_queued.clear();
        finish();
    }
}

void AssistantChat::clear()
{
    stop();
    beginResetModel();
    m_rows.clear();
    endResetModel();
    forget();
    emit countChanged();
}

QVariant AssistantChat::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= count())
        return {};
    const Row &r = m_rows[index.row()];
    switch (role) {
    case Mine: return r.mine;
    case Body: return r.text;
    case Html:
        if (r.html.isEmpty() && !r.mine && !r.text.isEmpty())
            r.html = render(r.text, r.sources);
        return r.html;
    case Failed: return r.failed;
    case Working: return r.working;
    case Sources: return r.sources;
    case Lesson: return r.lesson;
    case Stage: return index.row() == count() - 1 && !m_waiting.isEmpty() ? QString("Buscando en fuentes confiables…") : QString();
    }
    return {};
}

QHash<int, QByteArray> AssistantChat::roleNames() const
{
    return {{Mine, "mine"}, {Body, "body"}, {Html, "html"}, {Failed, "failed"}, {Working, "working"}, {Sources, "sources"}, {Lesson, "lesson"}, {Stage, "stage"}};
}
