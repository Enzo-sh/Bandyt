#include <memory>
#include "Sync.h"
#include "BookmarkModel.h"
#include "QrCode.h"
#include "Vault.h"
#include <QDateTime>
#include <QFile>
#include <QJsonDocument>
#include <QNetworkInterface>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QSysInfo>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUdpSocket>
#include <QUrl>

static constexpr quint16 kPort = 47821;
static constexpr int kPorts = 8, kMaxBody = 8 * 1024 * 1024, kMaxConnections = 12;
static constexpr auto kB64 = QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals;

static QByteArray randomKey()
{
    QByteArray b(32, Qt::Uninitialized);
    QRandomGenerator::system()->generate(reinterpret_cast<quint32 *>(b.data()), reinterpret_cast<quint32 *>(b.data() + 32));
    return b;
}
static QByteArray unbase(const QJsonValue &v) { return QByteArray::fromBase64(v.toString().toLatin1(), kB64); }
static QString rebase(const QByteArray &b) { return QString::fromLatin1(b.toBase64(kB64)); }
static QByteArray compact(const QJsonObject &o) { return QJsonDocument(o).toJson(QJsonDocument::Compact); }
static QString tidy(const QString &s) { return s.simplified().left(40); }

// Vinculada a un propósito y a un pedido: una respuesta vieja no sirve para otro.
static QJsonObject sealed(const QByteArray &key, const QJsonObject &o, const QByteArray &bound) { return {{"c", rebase(Vault::seal(key, compact(o), bound))}}; }
static QJsonObject opened(const QByteArray &key, const QJsonValue &c, const QByteArray &bound, bool *ok)
{
    return QJsonDocument::fromJson(Vault::open(key, unbase(c), bound, ok)).object();
}

static bool fromHome(const QHostAddress &a)
{
    bool v4 = false;
    const quint32 ip = a.toIPv4Address(&v4);
    return a.isLoopback() || (v4 && ((ip >> 24) == 10 || (ip >> 20) == 0xAC1 || (ip >> 16) == 0xC0A8 || (ip >> 16) == 0xA9FE));
}

Sync::Sync(const QString &path, BookmarkStore *bookmarks, Tabs tabs, QObject *parent)
    : QObject(parent), m_path(path), m_bookmarks(bookmarks), m_tabs(std::move(tabs))
{
    QFile f(path);
    const QJsonObject o = f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
    m_id = o["id"].toString(rebase(randomKey().left(9)));
    m_name = o["nombre"].toString(tidy(QSysInfo::machineHostName()));
    m_devices = o["equipos"].toArray();
    m_onceTimer.setSingleShot(true);
    m_onceTimer.setInterval(5 * 60 * 1000);
    connect(&m_onceTimer, &QTimer::timeout, this, &Sync::stopPairing);
    listen();
}

Sync::~Sync() = default;

int Sync::port() const { return m_server ? m_server->serverPort() : 0; }

void Sync::save() const
{
    QSaveFile f(m_path);
    if (!f.open(QIODevice::WriteOnly) || !f.setPermissions(QFile::ReadOwner | QFile::WriteOwner))
        return;
    f.write(QJsonDocument(QJsonObject{{"id", m_id}, {"nombre", m_name}, {"equipos", m_devices}}).toJson());
    f.commit();
}

void Sync::setName(const QString &name)
{
    if (tidy(name).isEmpty() || tidy(name) == m_name)
        return;
    m_name = tidy(name);
    save();
    emit changed();
}

QVariantList Sync::devices() const
{
    QVariantList out;
    for (const auto &v : m_devices) {
        const QJsonObject d = v.toObject();
        out << QVariantMap{{"id", d["id"].toString()}, {"name", d["nombre"].toString()}, {"seen", d["visto"].toDouble()},
                           {"tabs", d["pestanas"].toArray().toVariantList()}, {"waiting", d["enviar"].toArray().size()}};
    }
    return out;
}

void Sync::listen()
{
    const bool wanted = !m_devices.isEmpty() || !m_once.isEmpty();
    if (!wanted) {
        delete m_server;
        delete m_finder;
        m_server = nullptr;
        m_finder = nullptr;
        return;
    }
    if (m_server)
        return;
    m_server = new QTcpServer(this);
    m_server->setMaxPendingConnections(kMaxConnections);
    connect(m_server, &QTcpServer::newConnection, this, &Sync::accept);
    for (int i = 0; i < kPorts && !m_server->isListening(); ++i)
        m_server->listen(QHostAddress::AnyIPv4, kPort + i);
    if (!m_server->isListening()) {
        delete m_server;
        m_server = nullptr;
        return;
    }
    // La dirección de la PC cambia seguido: el teléfono pregunta a la red dónde está.
    m_finder = new QUdpSocket(this);
    m_finder->bind(QHostAddress::AnyIPv4, kPort, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint);
    connect(m_finder, &QUdpSocket::readyRead, this, [this] {
        while (m_finder->hasPendingDatagrams()) {
            QByteArray data(int(std::min<qint64>(m_finder->pendingDatagramSize(), 200)), 0);
            QHostAddress from;
            quint16 port = 0;
            m_finder->readDatagram(data.data(), data.size(), &from, &port);
            if (!data.startsWith("bandyt-busca:") || !fromHome(from))
                continue;
            const QString id = QString::fromLatin1(data.mid(13));
            for (const auto &d : std::as_const(m_devices))
                if (d.toObject()["id"].toString() == id)
                    m_finder->writeDatagram("bandyt-aca:" + QByteArray::number(m_server->serverPort()), from, port);
        }
    });
}

QString Sync::address()
{
    QString fallback;
    for (const QNetworkInterface &i : QNetworkInterface::allInterfaces()) {
        static const QStringList virtualNames{"docker", "br-", "veth", "virbr", "tun", "tap", "tailscale", "wg", "zt", "vmnet", "vboxnet"};
        const auto flags = i.flags();
        if (!(flags & QNetworkInterface::IsUp) || !(flags & QNetworkInterface::IsRunning) || (flags & QNetworkInterface::IsLoopBack))
            continue;
        const bool odd = std::any_of(virtualNames.begin(), virtualNames.end(), [&](const QString &n) { return i.name().startsWith(n); });
        for (const QNetworkAddressEntry &e : i.addressEntries())
            if (e.ip().protocol() == QAbstractSocket::IPv4Protocol && fromHome(e.ip()) && !e.ip().isLinkLocal()) {
                if (!odd)
                    return e.ip().toString();
                fallback = e.ip().toString();
            }
    }
    return fallback;
}

// ---------- Vincular ----------
void Sync::startPairing()
{
    m_once = randomKey();
    m_problem.clear();
    listen();
    const QString ip = qEnvironmentVariable("BANDYT_SYNC_IP", address());
    if (!m_server)
        m_problem = "No se pudo abrir un puerto en tu equipo.";
    else if (ip.isEmpty())
        m_problem = "Tu equipo no está conectado a una red local.";
    if (!m_problem.isEmpty()) {
        m_once.clear();
        m_link.clear();
        listen();
    } else {
        m_link = QString("http://%1:%2/#%3").arg(ip).arg(m_server->serverPort()).arg(rebase(m_once));
        m_onceTimer.start();
    }
    emit pairingChanged();
}

void Sync::stopPairing()
{
    m_once.clear();
    m_link.clear();
    m_onceTimer.stop();
    m_candidate = {};
    if (m_asking)
        reply(m_asking, 403, "{}");
    m_asking = nullptr;
    // Cerrar el puerto espera a que salga la última respuesta.
    QTimer::singleShot(1000, this, &Sync::listen);
    emit pairingChanged();
}

QStringList Sync::code() const { return m_link.isEmpty() ? QStringList() : qrCode(m_link.toUtf8()); }

void Sync::pair(QTcpSocket *s, const QJsonObject &o)
{
    bool ok = false;
    const QJsonObject d = m_once.isEmpty() || m_asking ? QJsonObject() : opened(m_once, o["c"], "bandyt-vincular-1", &ok);
    if (!ok || d["id"].toString().size() < 8 || d["id"].toString().size() > 64)
        return reply(s, 403, "{}");
    m_candidate = {{"id", d["id"]}, {"nombre", tidy(d["nombre"].toString())}};
    if (m_candidate["nombre"].toString().isEmpty())
        m_candidate["nombre"] = "Teléfono";
    m_asking = s; // se contesta cuando alguien acepte en la PC
    emit pairRequested(m_candidate["nombre"].toString());
}

void Sync::answer(bool accept)
{
    if (!m_asking || m_candidate.isEmpty() || !accept)
        return stopPairing();
    const QByteArray key = randomKey();
    QJsonObject d = m_candidate;
    d["clave"] = rebase(key);
    d["visto"] = double(QDateTime::currentMSecsSinceEpoch());
    for (qsizetype i = m_devices.size() - 1; i >= 0; --i)
        if (m_devices[i].toObject()["id"] == d["id"])
            m_devices.removeAt(i);
    m_devices << d;
    save();
    reply(m_asking, 200, compact(sealed(m_once, {{"clave", d["clave"]}, {"id", m_id}, {"nombre", m_name}}, "bandyt-vinculado-1")));
    m_asking = nullptr;
    const QString name = d["nombre"].toString();
    stopPairing();
    emit changed();
    emit paired(name);
}

void Sync::remove(const QString &id)
{
    for (qsizetype i = m_devices.size() - 1; i >= 0; --i)
        if (m_devices[i].toObject()["id"].toString() == id)
            m_devices.removeAt(i);
    save();
    listen();
    emit changed();
}

bool Sync::send(const QString &id, const QString &url, const QString &title)
{
    const QUrl u(url);
    if (u.scheme() != "http" && u.scheme() != "https")
        return false;
    for (qsizetype i = 0; i < m_devices.size(); ++i) {
        QJsonObject d = m_devices[i].toObject();
        if (d["id"].toString() != id)
            continue;
        QJsonArray list = d["enviar"].toArray();
        list << QJsonObject{{"u", url}, {"t", title}};
        while (list.size() > 20)
            list.removeFirst();
        d["enviar"] = list;
        m_devices[i] = d;
        save();
        emit changed();
        return true;
    }
    return false;
}

// ---------- Sincronizar ----------
QJsonArray Sync::merge(BookmarkStore *store, const QJsonArray &remote, qint64 offset)
{
    struct Mine { qint64 id, at; QString title, folder; };
    Database *db = store->db();
    QHash<QString, Mine> mine;
    auto q = db->query("SELECT id,url,title,folder,changed FROM bookmarks");
    while (q.next())
        mine[q.value(1).toString()] = {q.value(0).toLongLong(), q.value(4).toLongLong(), q.value(2).toString(), q.value(3).toString()};
    auto g = db->query("SELECT url,at FROM bookmarks_gone");
    while (g.next())
        if (const QString u = g.value(0).toString(); !mine.contains(u))
            mine[u] = {0, g.value(1).toLongLong(), {}, {}};

    bool touched = false;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    db->transaction();
    for (const auto &v : remote) {
        const QJsonObject r = v.toObject();
        const QUrl url(r["u"].toString());
        const QString u = url.toString();
        if ((url.scheme() != "http" && url.scheme() != "https") || u.size() > 4096)
            continue;
        const qint64 at = std::min(now, qint64(r["a"].toDouble()) + offset);
        const auto it = mine.constFind(u);
        if (it != mine.constEnd() && it->at >= at) {
            if (it->at == at)
                mine.erase(it); // iguales: nada que mandar
            continue;
        }
        const qint64 id = it == mine.constEnd() ? 0 : it->id;
        const QString title = r["t"].toString().left(500), folder = r["f"].toString().left(200);
        if (r["d"].toBool()) {
            if (id)
                db->query("DELETE FROM bookmarks WHERE id=?", {id});
            db->query("INSERT OR REPLACE INTO bookmarks_gone(url,at) VALUES(?,?)", {u, at});
        } else {
            const QString t = title.isEmpty() ? u : title, f = folder.isNull() ? QString("") : folder;
            if (id)
                db->query("UPDATE bookmarks SET title=?, folder=? WHERE id=?", {t, f, id});
            else
                db->query("INSERT INTO bookmarks(url,title,folder,position,created) VALUES(?,?,?,(SELECT coalesce(max(position),0)+1 FROM bookmarks),?)", {u, t, f, at});
            db->query("UPDATE bookmarks SET changed=? WHERE url=?", {at, u}); // la fecha es la del cambio, no la de hoy
        }
        mine.remove(u);
        touched = true;
    }
    db->query("DELETE FROM bookmarks_gone WHERE at<?", {now - 180ll * 86400000});
    db->commit();
    if (touched)
        store->refresh();

    QJsonArray out;
    for (auto it = mine.cbegin(); it != mine.cend(); ++it) {
        QJsonObject o{{"u", it.key()}, {"a", double(it->at - offset)}};
        if (it->id) {
            o["t"] = it->title;
            o["f"] = it->folder;
        } else {
            o["d"] = true;
        }
        out << o;
    }
    return out;
}

qsizetype Sync::known(const QJsonObject &o, const QByteArray &purpose, const QString &counter, QJsonObject *in)
{
    const QString id = o["d"].toString();
    for (qsizetype i = 0; i < m_devices.size(); ++i) {
        QJsonObject d = m_devices[i].toObject();
        if (d["id"].toString() != id)
            continue;
        bool ok = false;
        *in = opened(unbase(d["clave"]), o["c"], purpose + id.toUtf8(), &ok);
        // Cada pedido lleva un número mayor que el anterior: uno capturado en la red y repetido no entra.
        if (!ok || !(in->value("orden").toDouble() > d[counter].toDouble()))
            return -1;
        d[counter] = in->value("orden");
        m_devices[i] = d;
        return i;
    }
    return -1;
}

void Sync::sync(QTcpSocket *s, const QJsonObject &o)
{
    QJsonObject in;
    const qsizetype i = known(o, "bandyt-pedido-1:", "orden", &in);
    if (i < 0 || !in.contains("ahora"))
        return reply(s, 403, "{}");
    QJsonObject d = m_devices[i].toObject();
    const QByteArray key = unbase(d["clave"]);
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    // Los relojes no siempre coinciden: se corrige la diferencia si pasa de dos segundos.
    qint64 offset = now - qint64(in["ahora"].toDouble());
    if (std::abs(offset) < 2000)
        offset = 0;
    QJsonObject out{{"ahora", double(now)}, {"nombre", m_name}, {"marcadores", merge(m_bookmarks, in["marcadores"].toArray(), offset)},
                    {"pestanas", m_tabs()}, {"abrir", d["enviar"].toArray()}, {"quickzap", bool(m_ask)}};
    QJsonArray tabs;
    for (const auto &t : in["pestanas"].toArray())
        if (const QUrl u(t.toObject()["u"].toString()); (u.scheme() == "http" || u.scheme() == "https") && tabs.size() < 200)
            tabs << QJsonObject{{"u", u.toString()}, {"t", t.toObject()["t"].toString().left(300)}};
    d["pestanas"] = tabs;
    d["visto"] = double(now);
    d.remove("enviar");
    if (const QString n = tidy(in["nombre"].toString()); !n.isEmpty())
        d["nombre"] = n;
    m_devices[i] = d;
    save();
    // La respuesta se ata al número único de este pedido.
    reply(s, 200, compact(sealed(key, out, "bandyt-respuesta-1:" + o["c"].toString().left(16).toLatin1())));
    int shown = 0;
    for (const auto &v : in["abrir"].toArray())
        if (const QUrl u(v.toObject()["u"].toString()); (u.scheme() == "http" || u.scheme() == "https") && ++shown <= 20)
            emit arrived(u.toString(), v.toObject()["t"].toString().left(300), d["nombre"].toString());
    emit changed();
}

// ---------- Quickzap ----------
void Sync::ask(QTcpSocket *s, const QJsonObject &o)
{
    QJsonObject in;
    const qsizetype i = known(o, "bandyt-pregunta-1:", "ordenq", &in);
    const QString text = in["message"].toString().trimmed().left(8000);
    if (i < 0 || text.isEmpty() || !m_ask || s->property("pregunta").toBool())
        return reply(s, 403, "{}");
    save();
    QJsonObject question{{"message", text}, {"learn", true}, {"can_search", false}};
    if (in["conversation_id"].isDouble())
        question["conversation_id"] = in["conversation_id"];
    if (in["page"].isObject())
        question["page"] = in["page"];
    if (in["pages"].isArray())
        question["pages"] = in["pages"];
    s->setProperty("pregunta", true);
    s->write("HTTP/1.1 200 OK\r\nContent-Type: application/x-ndjson\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n");
    // Cada parte va atada a este pedido y a su posición: no se puede quitar, repetir ni cambiar de lugar.
    const QByteArray key = unbase(m_devices[i].toObject()["clave"]), bound = "bandyt-parte-1:" + o["c"].toString().left(16).toLatin1() + ':';
    auto number = std::make_shared<int>(0);
    const QPointer<QTcpSocket> socket = s;
    const auto part = [socket, key, bound, number](const QJsonObject &p) {
        if (!socket || socket->state() != QAbstractSocket::ConnectedState)
            return;
        socket->write(compact(sealed(key, p, bound + QByteArray::number((*number)++))) + '\n');
        if (p["fin"].toBool())
            socket->disconnectFromHost();
    };
    QObject *job = m_ask(question, part);
    if (!job)
        return;
    connect(s, &QTcpSocket::disconnected, job, &QObject::deleteLater);
    // El modelo puede tardar en cargar: una señal cada tanto muestra que la PC sigue ahí.
    auto *pulse = new QTimer(job);
    connect(pulse, &QTimer::timeout, job, [part] { part({{"type", "wait"}}); });
    pulse->start(8000);
}

// ---------- Servidor: lo mínimo de HTTP ----------
void Sync::accept()
{
    while (QTcpSocket *s = m_server->nextPendingConnection()) {
        if (!fromHome(s->peerAddress()) || m_buffers.size() >= kMaxConnections) {
            s->abort();
            s->deleteLater();
            continue;
        }
        m_buffers[s] = {};
        connect(s, &QTcpSocket::disconnected, this, [this, s] {
            m_buffers.remove(s);
            s->deleteLater();
        });
        connect(s, &QObject::destroyed, this, [this, s] { m_buffers.remove(s); });
        QTimer::singleShot(90000, s, [s] { if (!s->property("pregunta").toBool()) s->abort(); });
        connect(s, &QTcpSocket::readyRead, this, [this, s] {
            if (!m_buffers.contains(s))
                return void(s->readAll());
            QByteArray &b = m_buffers[s];
            b += s->readAll();
            const qsizetype head = b.indexOf("\r\n\r\n");
            if (head < 0) {
                if (b.size() > 16384)
                    s->abort();
                return;
            }
            qint64 length = 0;
            for (const QByteArray &line : b.first(head).split('\n'))
                if (line.toLower().startsWith("content-length:"))
                    length = line.mid(15).trimmed().toLongLong();
            if (length < 0 || length > kMaxBody)
                return s->abort();
            if (b.size() < head + 4 + length)
                return;
            const QList<QByteArray> first = b.first(b.indexOf("\r\n")).split(' ');
            const QByteArray body = b.mid(head + 4, length);
            m_buffers.remove(s); // un pedido por conexión
            handle(s, first.value(0), first.value(1), body);
        });
    }
}

void Sync::reply(QTcpSocket *s, int status, const QByteArray &body, const QByteArray &type)
{
    s->write("HTTP/1.1 " + QByteArray::number(status) + (status == 200 ? " OK" : " No") + "\r\nContent-Type: " + type
             + "\r\nContent-Length: " + QByteArray::number(body.size())
             + "\r\nCache-Control: no-store\r\nReferrer-Policy: no-referrer\r\nX-Frame-Options: DENY\r\nConnection: close\r\n\r\n" + body);
    s->disconnectFromHost();
}

void Sync::handle(QTcpSocket *s, const QByteArray &method, const QByteArray &path, const QByteArray &body)
{
    if (method == "GET" && path == "/" && !m_once.isEmpty()) {
        QFile f(":/bandyt/sync/vincular.html");
        return f.open(QIODevice::ReadOnly) ? reply(s, 200, f.readAll(), "text/html; charset=utf-8") : reply(s, 404, {});
    }
    if (method != "POST")
        return reply(s, 404, {});
    const QJsonObject o = QJsonDocument::fromJson(body).object();
    if (path == "/vincular")
        return pair(s, o);
    if (path == "/sincronizar")
        return sync(s, o);
    if (path == "/preguntar")
        return ask(s, o);
    reply(s, 404, {});
}
