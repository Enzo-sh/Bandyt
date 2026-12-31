#include "ExtensionStore.h"
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTimer>
#include <QWebEngineExtensionManager>
#include <QtEndian>
#include <QVersionNumber>
#include <private/qzipreader_p.h>
#include <private/qzipwriter_p.h>

// Servicio de Chrome Web Store. La variable es para las pruebas.
static QString store() { return qEnvironmentVariable("BANDYT_TIENDA", "https://clients2.google.com/service/update2/crx"); }
static QJsonObject manifestOf(const QWebEngineExtensionInfo &e);

ExtensionStore::ExtensionStore(QWebEngineExtensionManager *manager, const QString &workDir, const QString &stateFile, QObject *parent)
    : QAbstractListModel(parent), m_manager(manager), m_workDir(workDir), m_stateFile(stateFile)
{
    QFile state(stateFile);
    if (state.open(QIODevice::ReadOnly))
        for (const auto &v : QJsonDocument::fromJson(state.readAll()).array())
            m_off << v.toString();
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
    connect(&m_timer, &QTimer::timeout, this, [this] {
        m_timer.start(12 * 3600 * 1000);
        checkUpdates();
    });
    connect(manager, &QWebEngineExtensionManager::loadFinished, this, [this](const QWebEngineExtensionInfo &e) {
        refresh();
        if (!m_folder.isEmpty())
            finishUpdate(e.error());
        else
            QTimer::singleShot(0, this, &ExtensionStore::restoreEnabled);
    });
    connect(manager, &QWebEngineExtensionManager::unloadFinished, this, [this] {
        refresh();
        if (!m_folder.isEmpty())
            QTimer::singleShot(0, this, &ExtensionStore::replaceFiles);
    });
    connect(manager, &QWebEngineExtensionManager::uninstallFinished, this, &ExtensionStore::refresh);
    refresh();
    QTimer::singleShot(0, this, &ExtensionStore::restoreEnabled);
}

// El motor las carga apagadas en cada inicio.
void ExtensionStore::restoreEnabled()
{
    bool any = false;
    for (const auto &e : std::as_const(m_items))
        if (!e.isEnabled() && e.isLoaded() && !m_off.contains(e.id()) && m_pending.isEmpty()) {
            m_manager->setExtensionEnabled(e, true);
            any = true;
        }
    if (any)
        refresh();
}

void ExtensionStore::remember(const QString &id, bool enabled)
{
    if (m_off.contains(id) != enabled)
        return;
    enabled ? void(m_off.removeAll(id)) : m_off.append(id);
    QSaveFile f(m_stateFile);
    if (f.open(QIODevice::WriteOnly) && f.write(QJsonDocument(QJsonArray::fromStringList(m_off)).toJson()) > 0)
        f.commit();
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
    fetch(QUrl(store() + "?response=redirect&prodversion=140.0.0.0&acceptformat=crx3&x=id%3D" + id + "%26uc"), [this, id](const QByteArray &body) {
        if (body.isEmpty()) {
            setBusy(false);
            emit message("No se pudo descargar la extensión. Puede que ya no esté publicada.");
            return;
        }
        QString error;
        QByteArray key;
        const QByteArray zip = unpackCrx(body, id, &error, &key);
        if (zip.isEmpty()) {
            setBusy(false);
            emit message(error);
            return;
        }
        prepare(zip, key);
    });
}

void ExtensionStore::fetch(const QUrl &url, std::function<void(const QByteArray &)> done)
{
    QNetworkRequest r(url);
    r.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    r.setTransferTimeout(60000);
    auto *reply = m_net.get(r);
    connect(reply, &QNetworkReply::finished, this, [reply, done] {
        reply->deleteLater();
        done(reply->error() == QNetworkReply::NoError ? reply->readAll() : QByteArray());
    });
}

void ExtensionStore::schedule(bool enabled)
{
    if (enabled)
        m_timer.start(5 * 60 * 1000);
    else
        m_timer.stop();
}

void ExtensionStore::checkUpdates()
{
    if (m_busy || !m_queue.isEmpty())
        return;
    // Las de la tienda llevan la clave del autor, que fija su identificador.
    for (const auto &e : std::as_const(m_items))
        if (manifestOf(e).contains("key"))
            m_queue << e.id();
    nextUpdate();
}

void ExtensionStore::nextUpdate()
{
    if (m_queue.isEmpty() || m_busy)
        return;
    const QString id = m_queue.takeFirst();
    const auto e = find(id);
    const QString version = manifestOf(e)["version"].toString();
    if (version.isEmpty())
        return nextUpdate();
    fetch(QUrl(store() + "?response=updatecheck&prodversion=140.0.0.0&acceptformat=crx3&x=id%3D" + id + "%26v%3D" + version + "%26uc"), [this, id, version](const QByteArray &xml) {
        static const QRegularExpression tag("<updatecheck\\b[^>]*>"), address("\\bcodebase=[\"']([^\"']+)"), number("\\bversion=[\"']([\\d.]+)");
        const QString found = tag.match(QString::fromUtf8(xml)).captured();
        const QString next = number.match(found).captured(1);
        const QUrl from(address.match(found).captured(1).replace("&amp;", "&"));
        const bool safe = from.scheme() == "https" || qEnvironmentVariableIsSet("BANDYT_TIENDA");
        if (m_busy || !safe || next.isEmpty() || QVersionNumber::fromString(next) <= QVersionNumber::fromString(version))
            return nextUpdate();
        setBusy(true);
        fetch(from, [this, id](const QByteArray &body) {
            QString error;
            QByteArray key;
            const QByteArray zip = unpackCrx(body, id, &error, &key);
            if (zip.isEmpty()) {
                setBusy(false);
                return nextUpdate();
            }
            prepare(zip, key, id);
        });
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

QByteArray ExtensionStore::unpackCrx(const QByteArray &d, const QString &expectedId, QString *error, QByteArray *publicKey)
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
            if (const QByteArray key = fields(proof).value(1); !crxId.isEmpty() && QCryptographicHash::hash(key, QCryptographicHash::Sha256).left(16) == crxId) {
                match = true;
                if (publicKey)
                    *publicKey = key;
            }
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

// Agrega al manifiesto la clave del autor: así la extensión conserva su identificador
// de la tienda, y con él sus datos y sus actualizaciones.
static bool addKey(const QString &path, const QByteArray &publicKey)
{
    const QString original = path + ".original";
    QFile::remove(original);
    if (!QFile::rename(path, original))
        return false;
    bool ok = false;
    {
        QZipReader in(original);
        QZipWriter out(path);
        for (const auto &e : in.fileInfoList()) {
            if (!e.isFile)
                continue;
            QByteArray data = in.fileData(e.filePath);
            if (e.filePath == "manifest.json") {
                auto m = QJsonDocument::fromJson(data.startsWith("\xef\xbb\xbf") ? data.mid(3) : data).object();
                if (m.isEmpty())
                    break;
                m["key"] = QString::fromLatin1(publicKey.toBase64());
                data = QJsonDocument(m).toJson();
                ok = true;
            }
            out.addFile(e.filePath, data);
        }
        out.close();
        ok = ok && out.status() == QZipWriter::NoError;
    }
    QFile::remove(original);
    return ok;
}

void ExtensionStore::prepare(const QByteArray &zip, const QByteArray &publicKey, const QString &updating)
{
    m_pending = m_workDir + "/pendiente.zip";
    QFile f(m_pending);
    if (!f.open(QIODevice::WriteOnly) || f.write(zip) != zip.size()) {
        setBusy(false);
        emit message("No se pudo guardar la extensión.");
        return;
    }
    f.close();
    if (!publicKey.isEmpty() && !addKey(m_pending, publicKey)) {
        QFile::remove(m_pending);
        m_pending.clear();
        setBusy(false);
        emit message("El archivo de la extensión está dañado.");
        return;
    }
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
    m_updating = updating;
    if (!updating.isEmpty()) {
        const auto old = find(updating);
        m_keepDisabled = !old.isEnabled();
        const QStringList before = describeAccess(manifestOf(old)), after = describeAccess(manifest);
        if (std::all_of(after.begin(), after.end(), [&](const QString &a) { return before.contains(a); })) {
            reader.close();
            return confirmInstall(true);
        }
    }
    emit confirmationNeeded(name, describeAccess(manifest));
}

void ExtensionStore::confirmInstall(bool accept)
{
    if (m_pending.isEmpty())
        return;
    if (accept) {
        const auto old = m_updating.isEmpty() ? QWebEngineExtensionInfo() : find(m_updating);
        if (old.id().isEmpty()) {
            m_updating.clear();
            m_manager->installExtension(m_pending);
        } else {
            // Se cambian los archivos en su misma carpeta: instalarla de nuevo dejaría las dos.
            m_folder = old.path();
            m_manager->unloadExtension(old);
        }
        return;
    }
    QFile::remove(m_pending);
    m_pending.clear();
    m_updating.clear();
    m_keepDisabled = false;
    setBusy(false);
    nextUpdate();
}

void ExtensionStore::replaceFiles()
{
    const QString fresh = m_folder + ".nueva", old = m_folder + ".vieja";
    QDir(fresh).removeRecursively();
    QDir(old).removeRecursively();
    bool ok = QDir().mkpath(fresh);
    {
        QZipReader zip(m_pending);
        for (const auto &e : zip.fileInfoList()) {
            const QString clean = QDir::cleanPath(e.filePath);
            if (!e.isFile || clean.startsWith("..") || QDir::isAbsolutePath(clean))
                continue;
            const QString to = fresh + "/" + clean;
            QDir().mkpath(QFileInfo(to).path());
            QFile f(to);
            const QByteArray data = zip.fileData(e.filePath);
            ok = ok && f.open(QIODevice::WriteOnly) && f.write(data) == data.size();
        }
    }
    ok = ok && QFile::exists(fresh + "/manifest.json") && QDir().rename(m_folder, old);
    if (ok && !QDir().rename(fresh, m_folder)) {
        QDir().rename(old, m_folder);
        ok = false;
    }
    QDir(fresh).removeRecursively();
    QDir(old).removeRecursively();
    m_manager->loadExtension(m_folder); // la nueva, o la anterior si algo falló
}

void ExtensionStore::finishUpdate(const QString &problem)
{
    const QString id = m_updating;
    const bool enable = !m_keepDisabled;
    QFile::remove(m_pending);
    m_pending.clear();
    m_updating.clear();
    m_folder.clear();
    m_keepDisabled = false;
    setBusy(false);
    QTimer::singleShot(0, this, [this, id, enable] { setEnabled(id, enable); });
    emit message(problem.isEmpty() ? "Se actualizó " + find(id).name() : "No se pudo actualizar una extensión: " + problem);
    QTimer::singleShot(500, this, &ExtensionStore::nextUpdate);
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
    remember(id, enabled);
    refresh();
}

void ExtensionStore::remove(const QString &id)
{
    if (const auto e = find(id); !e.id().isEmpty())
    {
        remember(id, true);
        m_manager->uninstallExtension(e);
    }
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
