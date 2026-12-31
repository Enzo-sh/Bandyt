#include "ExtensionStore.h"
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QTimer>
#include <QWebEngineExtensionManager>
#include <QtEndian>
#include <private/qzipreader_p.h>

ExtensionStore::ExtensionStore(QWebEngineExtensionManager *manager, const QString &workDir, QObject *parent)
    : QAbstractListModel(parent), m_manager(manager), m_workDir(workDir)
{
    QDir().mkpath(workDir);
    connect(manager, &QWebEngineExtensionManager::installFinished, this, [this](const QWebEngineExtensionInfo &e) {
        QFile::remove(m_pending);
        m_pending.clear();
        setBusy(false);
        refresh();
        // En la vuelta siguiente: el motor todavía está terminando de instalarla.
        if (e.error().isEmpty())
            QTimer::singleShot(0, this, [this, id = e.id()] { setEnabled(id, true); });
        emit message(e.error().isEmpty() ? "Se instaló " + e.name() : "No se pudo instalar: " + e.error());
    });
    connect(manager, &QWebEngineExtensionManager::loadFinished, this, &ExtensionStore::refresh);
    connect(manager, &QWebEngineExtensionManager::unloadFinished, this, &ExtensionStore::refresh);
    connect(manager, &QWebEngineExtensionManager::uninstallFinished, this, &ExtensionStore::refresh);
    refresh();
}

void ExtensionStore::refresh()
{
    beginResetModel();
    m_items.clear();
    for (const auto &e : m_manager->extensions())
        if (e.isInstalled()) // deja afuera los componentes internos del motor
            m_items << e;
    endResetModel();
    emit changed();
}

QString ExtensionStore::idFrom(const QString &reference)
{
    static const QRegularExpression id("(?:^|/)([a-p]{32})(?:$|[/?#])");
    return id.match(reference.trimmed()).captured(1);
}

void ExtensionStore::installFromStore(const QString &reference)
{
    const QString id = idFrom(reference);
    if (id.isEmpty() || m_busy) {
        if (id.isEmpty())
            emit message("Eso no es una dirección de Chrome Web Store.");
        return;
    }
    setBusy(true);
    QNetworkRequest r(QUrl("https://clients2.google.com/service/update2/crx?response=redirect&prodversion=140.0.0.0"
                           "&acceptformat=crx3&x=id%3D" + id + "%26uc"));
    r.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    r.setTransferTimeout(60000);
    auto *reply = m_net.get(r);
    connect(reply, &QNetworkReply::finished, this, [this, reply, id] {
        reply->deleteLater();
        const QByteArray body = reply->readAll();
        if (reply->error() != QNetworkReply::NoError || body.isEmpty()) {
            setBusy(false);
            emit message("No se pudo descargar la extensión. Puede que ya no esté publicada.");
            return;
        }
        QString error;
        const QByteArray zip = unpackCrx(body, id, &error);
        if (zip.isEmpty()) {
            setBusy(false);
            emit message(error);
            return;
        }
        prepare(zip);
    });
}

void ExtensionStore::installFile(const QUrl &file)
{
    QFile f(file.toLocalFile());
    if (m_busy || !f.open(QIODevice::ReadOnly))
        return;
    setBusy(true);
    QByteArray data = f.readAll();
    if (data.startsWith("Cr24")) {
        QString error;
        data = unpackCrx(data, {}, &error);
        if (data.isEmpty()) {
            setBusy(false);
            emit message(error);
            return;
        }
    }
    prepare(data);
}

// Lee un entero de longitud variable de protobuf.
static bool varint(const QByteArray &b, qsizetype &pos, quint64 &out)
{
    out = 0;
    for (int shift = 0; pos < b.size() && shift < 64; shift += 7) {
        const quint8 c = quint8(b[pos++]);
        out |= quint64(c & 0x7f) << shift;
        if (!(c & 0x80))
            return true;
    }
    return false;
}

// Campos de tipo bytes de un mensaje protobuf, por número.
static QMultiMap<quint64, QByteArray> fields(const QByteArray &b)
{
    QMultiMap<quint64, QByteArray> out;
    for (qsizetype pos = 0; pos < b.size();) {
        quint64 tag = 0, len = 0;
        if (!varint(b, pos, tag) || (tag & 7) != 2 || !varint(b, pos, len) || len > quint64(b.size() - pos))
            break;
        out.insert(tag >> 3, b.mid(pos, qsizetype(len)));
        pos += qsizetype(len);
    }
    return out;
}

QByteArray ExtensionStore::unpackCrx(const QByteArray &d, const QString &expectedId, QString *error)
{
    *error = "El archivo de la extensión está dañado.";
    if (d.size() < 12 || !d.startsWith("Cr24") || qFromLittleEndian<quint32>(d.constData() + 4) != 3)
        return {};
    const quint32 size = qFromLittleEndian<quint32>(d.constData() + 8);
    if (size > quint32(d.size() - 12))
        return {};
    const auto header = fields(d.mid(12, size));
    const QByteArray crxId = fields(header.value(10000)).value(1);
    // El identificador es el comienzo del SHA-256 de la clave pública del autor.
    bool match = false;
    for (const quint64 kind : {2, 3})
        for (const QByteArray &proof : header.values(kind))
            match |= !crxId.isEmpty() && QCryptographicHash::hash(fields(proof).value(1), QCryptographicHash::Sha256).left(16) == crxId;
    QString id;
    for (const char c : crxId.toHex())
        id += QChar('a' + QString(QChar(c)).toInt(nullptr, 16));
    if (!match || (!expectedId.isEmpty() && id != expectedId)) {
        *error = "La extensión recibida no es la que se pidió.";
        return {};
    }
    return d.mid(12 + size);
}

QStringList ExtensionStore::describeAccess(const QJsonObject &m)
{
    QStringList hosts, out;
    const auto collect = [&](const QJsonValue &v) {
        for (const auto &h : v.toArray())
            if (!hosts.contains(h.toString()))
                hosts << h.toString();
    };
    collect(m["host_permissions"]);
    for (const auto &c : m["content_scripts"].toArray())
        collect(c.toObject()["matches"]);
    const bool all = std::any_of(hosts.begin(), hosts.end(), [](const QString &h) {
        return h == "<all_urls>" || h.startsWith("*://*/") || h.startsWith("https://*/") || h.startsWith("http://*/");
    });
    if (all)
        out << "Leer y cambiar los datos en todos los sitios que visites";
    else if (!hosts.isEmpty())
        out << "Leer y cambiar los datos en: " + hosts.mid(0, 5).join(", ") + (hosts.size() > 5 ? " y otros" : "");
    static const QMap<QString, QString> known{
        {"tabs", "Ver tus pestañas abiertas"}, {"history", "Leer tu historial"}, {"bookmarks", "Leer y cambiar tus marcadores"},
        {"cookies", "Leer las cookies de esos sitios"}, {"downloads", "Manejar tus descargas"}, {"clipboardRead", "Leer lo que copies"},
        {"webRequest", "Observar el tráfico de los sitios"}, {"declarativeNetRequest", "Bloquear contenido"},
        {"nativeMessaging", "Comunicarse con programas de tu equipo"}, {"geolocation", "Conocer tu ubicación"},
        {"management", "Manejar otras extensiones"}, {"debugger", "Controlar páginas con el depurador"}, {"proxy", "Cambiar tu conexión"}};
    for (const auto &p : m["permissions"].toArray())
        if (known.contains(p.toString()))
            out << known[p.toString()];
    return out;
}

void ExtensionStore::prepare(const QByteArray &zip)
{
    m_pending = m_workDir + "/pendiente.zip";
    QFile f(m_pending);
    if (!f.open(QIODevice::WriteOnly) || f.write(zip) != zip.size()) {
        setBusy(false);
        emit message("No se pudo guardar la extensión.");
        return;
    }
    f.close();
    QZipReader reader(m_pending);
    const QByteArray raw = reader.fileData("manifest.json");
    const QJsonObject manifest = QJsonDocument::fromJson(raw.startsWith("\xef\xbb\xbf") ? raw.mid(3) : raw).object();
    QString problem;
    if (manifest.isEmpty())
        problem = "El archivo no contiene una extensión.";
    else if (manifest["manifest_version"].toInt() < 3)
        problem = "Esa extensión usa el formato viejo (Manifest V2), que Chromium ya no admite.";
    else if (manifest.contains("theme"))
        problem = "Los temas de Chrome no cambian el aspecto de Bandyt.";
    if (!problem.isEmpty()) {
        reader.close();
        QFile::remove(m_pending);
        m_pending.clear();
        setBusy(false);
        emit message(problem);
        return;
    }
    // El nombre puede ser una clave de traducción: __MSG_appName__
    QString name = manifest["name"].toString();
    static const QRegularExpression msg("^__MSG_(.+)__$");
    if (const auto m = msg.match(name); m.hasMatch()) {
        for (const QString &locale : {QString("es"), QString("es_419"), manifest["default_locale"].toString()}) {
            const QJsonObject t = QJsonDocument::fromJson(reader.fileData("_locales/" + locale + "/messages.json")).object();
            for (auto it = t.begin(); it != t.end(); ++it)
                if (it.key().compare(m.captured(1), Qt::CaseInsensitive) == 0)
                    name = it.value().toObject()["message"].toString();
            if (!name.startsWith("__MSG_"))
                break;
        }
    }
    emit confirmationNeeded(name, describeAccess(manifest));
}

void ExtensionStore::confirmInstall(bool accept)
{
    if (m_pending.isEmpty())
        return;
    if (accept) {
        m_manager->installExtension(m_pending);
        return;
    }
    QFile::remove(m_pending);
    m_pending.clear();
    setBusy(false);
}

QWebEngineExtensionInfo ExtensionStore::find(const QString &id) const
{
    for (const auto &e : m_items)
        if (e.id() == id)
            return e;
    return {};
}

void ExtensionStore::setEnabled(const QString &id, bool enabled)
{
    const auto e = find(id);
    if (e.id().isEmpty())
        return;
    m_manager->setExtensionEnabled(e, enabled);
    refresh();
}

void ExtensionStore::remove(const QString &id)
{
    if (const auto e = find(id); !e.id().isEmpty())
        m_manager->uninstallExtension(e);
}

static QJsonObject manifestOf(const QWebEngineExtensionInfo &e)
{
    QFile f(e.path() + "/manifest.json");
    return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
}

QVariant ExtensionStore::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= count())
        return {};
    const auto &e = m_items[index.row()];
    switch (role) {
    case Id: return e.id();
    case Name: return e.name();
    case Description: return e.description();
    case Enabled: return e.isEnabled();
    case Popup: return e.actionPopupUrl();
    case Version: return manifestOf(e)["version"].toString();
    case Access: return describeAccess(manifestOf(e));
    }
    return {};
}

QHash<int, QByteArray> ExtensionStore::roleNames() const
{
    return {{Id, "extensionId"}, {Name, "name"}, {Description, "description"}, {Enabled, "active"},
            {Popup, "popupUrl"}, {Version, "version"}, {Access, "access"}};
}
