#include "PermissionStore.h"
#include "Settings.h"
#include "UrlTools.h"
#include <QQuickWebEngineProfile>
#include <QWebEnginePermission>

using P = QWebEnginePermission::PermissionType;

struct Kind { const char *key, *label, *question, *icon, *setting; };
static constexpr Kind kKinds[] = {
    {"camera", "Cámara", "usar tu cámara", "camera", "permCamera"},
    {"microphone", "Micrófono", "usar tu micrófono", "mic", "permMicrophone"},
    {"camera-mic", "Cámara y micrófono", "usar tu cámara y tu micrófono", "camera", "permCamera"},
    {"screen", "Compartir pantalla", "ver el contenido de tu pantalla", "screen", "permScreen"},
    {"location", "Ubicación", "conocer tu ubicación", "pin-map", "permLocation"},
    {"notifications", "Notificaciones", "enviarte notificaciones", "bell", "permNotifications"},
    {"clipboard", "Portapapeles", "leer lo que tenés copiado", "copy", "permClipboard"},
    {"fonts", "Fuentes instaladas", "ver las fuentes de tu equipo", "text", ""},
    {"pointer", "Capturar el puntero", "ocultar y capturar el puntero", "cursor", ""},
};

static const Kind *kind(const QString &key)
{
    for (const auto &k : kKinds)
        if (key == QLatin1String(k.key))
            return &k;
    return nullptr;
}

PermissionStore::PermissionStore(Database *db, Settings *settings, QObject *parent)
    : QAbstractListModel(parent), m_db(db), m_settings(settings)
{
    reload();
}

QString PermissionStore::typeFor(int t) const
{
    switch (P(t)) {
    case P::MediaVideoCapture: return "camera";
    case P::MediaAudioCapture: return "microphone";
    case P::MediaAudioVideoCapture: return "camera-mic";
    case P::DesktopVideoCapture:
    case P::DesktopAudioVideoCapture: return "screen";
    case P::Geolocation: return "location";
    case P::Notifications: return "notifications";
    case P::ClipboardReadWrite: return "clipboard";
    case P::LocalFontsAccess: return "fonts";
    case P::MouseLock: return "pointer";
    default: return {};
    }
}

QString PermissionStore::label(const QString &t) { const auto k = kind(t); return k ? k->label : t; }
QString PermissionStore::question(const QString &t) { const auto k = kind(t); return k ? k->question : t; }
QString PermissionStore::icon(const QString &t) { const auto k = kind(t); return k ? k->icon : "shield"; }

int PermissionStore::decision(const QUrl &url, const QString &type) const
{
    const QString origin = UrlTools::origin(url);
    for (const Row &r : m_rows)
        if (r.origin == origin && r.type == type)
            return r.allowed ? Allow : Block;
    if (type == "pointer")
        return Allow; // Chromium ya exige un gesto y Esc lo libera
    const auto blocked = [&](const char *setting) { return *setting && m_settings->get(setting).toString() == "block"; };
    const Kind *k = kind(type);
    if (!k || blocked(k->setting) || (type == "camera-mic" && blocked("permMicrophone")))
        return Block;
    return Ask;
}

void PermissionStore::remember(const QUrl &url, const QString &type, bool allow)
{
    const QString origin = UrlTools::origin(url);
    m_db->query("INSERT INTO permissions(origin,type,allowed) VALUES(?,?,?) ON CONFLICT(origin,type) DO UPDATE SET"
                " allowed=excluded.allowed", {origin, type, allow});
    syncEngine(origin, type, allow ? Allow : Block);
    reload();
}

void PermissionStore::forget(const QString &origin, const QString &type)
{
    m_db->query("DELETE FROM permissions WHERE origin=? AND type=?", {origin, type});
    syncEngine(origin, type, Ask);
    reload();
}

void PermissionStore::forgetAll()
{
    const auto rows = m_rows;
    m_db->query("DELETE FROM permissions");
    for (const Row &r : rows)
        syncEngine(r.origin, r.type, Ask);
    reload();
}

void PermissionStore::syncEngine(const QString &origin, const QString &type, int decision)
{
    // El motor guarda por su cuenta los permisos persistentes; se mantienen iguales.
    if (!m_profile)
        return;
    for (const P t : {P::Geolocation, P::Notifications, P::ClipboardReadWrite, P::LocalFontsAccess}) {
        if (typeFor(int(t)) != type)
            continue;
        const auto p = m_profile->queryPermission(QUrl(origin), t);
        if (!p.isValid())
            continue;
        if (decision == Allow) p.grant();
        else if (decision == Block) p.deny();
        else p.reset();
    }
}

QVariantList PermissionStore::forOrigin(const QUrl &url) const
{
    QVariantList out;
    const QString origin = UrlTools::origin(url);
    for (const Row &r : m_rows)
        if (r.origin == origin)
            out << QVariantMap{{"type", r.type}, {"label", label(r.type)}, {"icon", icon(r.type)}, {"allowed", r.allowed}};
    return out;
}

void PermissionStore::reload()
{
    beginResetModel();
    m_rows.clear();
    auto q = m_db->query("SELECT origin,type,allowed FROM permissions ORDER BY origin,type");
    while (q.next())
        m_rows << Row{q.value(0).toString(), q.value(1).toString(), q.value(2).toBool()};
    endResetModel();
    emit changed();
}

QVariant PermissionStore::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= count())
        return {};
    const Row &r = m_rows[index.row()];
    switch (role) {
    case Origin: return r.origin;
    case Type: return r.type;
    case Label: return label(r.type);
    case Allowed: return r.allowed;
    }
    return {};
}

QHash<int, QByteArray> PermissionStore::roleNames() const
{
    return {{Origin, "origin"}, {Type, "type"}, {Label, "label_"}, {Allowed, "allowed"}};
}
