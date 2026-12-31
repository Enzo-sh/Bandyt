#include "KeyStore.h"
#include <QRandomGenerator>

static QByteArray newKey()
{
    QByteArray k(32, Qt::Uninitialized);
    QRandomGenerator::system()->generate(reinterpret_cast<quint32 *>(k.data()), reinterpret_cast<quint32 *>(k.data() + 32));
    return k;
}

#ifdef Q_OS_WIN
#include <QFile>
#include <QSaveFile>
#include <windows.h>
#include <dpapi.h>

QByteArray KeyStore::masterKey(const QString &dataDir, QString *error)
{
    const QString path = dataDir + "/llave.dpapi";
    const auto run = [](const QByteArray &in, bool protect) {
        DATA_BLOB src{DWORD(in.size()), reinterpret_cast<BYTE *>(const_cast<char *>(in.data()))}, out{};
        const BOOL ok = protect ? CryptProtectData(&src, L"Bandyt", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)
                                : CryptUnprotectData(&src, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out);
        if (!ok)
            return QByteArray();
        const QByteArray r(reinterpret_cast<char *>(out.pbData), out.cbData);
        LocalFree(out.pbData);
        return r;
    };
    QFile f(path);
    if (f.exists()) {
        const QByteArray key = f.open(QIODevice::ReadOnly) ? run(f.readAll(), false) : QByteArray();
        if (key.size() != 32)
            *error = "Windows no pudo descifrar la clave guardada.";
        return key.size() == 32 ? key : QByteArray();
    }
    const QByteArray key = newKey();
    QSaveFile out(path);
    const QByteArray sealed = run(key, true);
    if (sealed.isEmpty() || !out.open(QIODevice::WriteOnly) || out.write(sealed) != sealed.size() || !out.commit()) {
        *error = "No se pudo guardar la clave.";
        return {};
    }
    return key;
}

#else
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusVariant>
#include <QEventLoop>
#include <QTimer>

struct Secret
{
    QDBusObjectPath session;
    QByteArray parameters, value;
    QString contentType;
};
Q_DECLARE_METATYPE(Secret)

static QDBusArgument &operator<<(QDBusArgument &a, const Secret &s)
{
    a.beginStructure();
    a << s.session << s.parameters << s.value << s.contentType;
    a.endStructure();
    return a;
}
static const QDBusArgument &operator>>(const QDBusArgument &a, Secret &s)
{
    a.beginStructure();
    a >> s.session >> s.parameters >> s.value >> s.contentType;
    a.endStructure();
    return a;
}
using StringMap = QMap<QString, QString>;
Q_DECLARE_METATYPE(StringMap)

static const QString kService = "org.freedesktop.secrets";
static const QString kRoot = "/org/freedesktop/secrets";

class PromptWaiter : public QObject
{
    Q_OBJECT
public:
    // Muestra el diálogo del llavero y espera la respuesta del usuario.
    bool run(const QString &path)
    {
        auto bus = QDBusConnection::sessionBus();
        bus.connect(kService, path, "org.freedesktop.Secret.Prompt", "Completed", this, SLOT(done(bool,QDBusVariant)));
        auto m = QDBusMessage::createMethodCall(kService, path, "org.freedesktop.Secret.Prompt", "Prompt");
        m << QString();
        if (bus.call(m).type() == QDBusMessage::ErrorMessage)
            return false;
        QTimer::singleShot(120000, &m_loop, &QEventLoop::quit);
        m_loop.exec();
        return m_ok;
    }
    QVariant result;
public slots:
    void done(bool dismissed, const QDBusVariant &value)
    {
        m_ok = !dismissed;
        result = value.variant();
        m_loop.quit();
    }

private:
    QEventLoop m_loop;
    bool m_ok = false;
};

static QDBusMessage call(const QString &path, const QString &iface, const QString &method, const QVariantList &args)
{
    auto m = QDBusMessage::createMethodCall(kService, path, "org.freedesktop.Secret." + iface, method);
    m.setArguments(args);
    return QDBusConnection::sessionBus().call(m, QDBus::Block, 15000);
}

static bool unlock(const QString &path)
{
    const auto r = call(kRoot, "Service", "Unlock", {QVariant::fromValue(QList<QDBusObjectPath>{QDBusObjectPath(path)})});
    if (r.type() == QDBusMessage::ErrorMessage)
        return false;
    const QString prompt = r.arguments().value(1).value<QDBusObjectPath>().path();
    return prompt == "/" || PromptWaiter().run(prompt);
}

QByteArray KeyStore::masterKey(const QString &, QString *error)
{
    qDBusRegisterMetaType<Secret>();
    qDBusRegisterMetaType<StringMap>();
    const StringMap attributes{{"application", "bandyt"}, {"purpose", "master-key"}};

    const auto opened = call(kRoot, "Service", "OpenSession", {"plain", QVariant::fromValue(QDBusVariant(QString()))});
    if (opened.type() == QDBusMessage::ErrorMessage) {
        *error = "Tu escritorio no tiene un llavero disponible. Instalá gnome-keyring o KWallet.";
        return {};
    }
    const QDBusObjectPath session = opened.arguments().value(1).value<QDBusObjectPath>();

    const auto found = call(kRoot, "Service", "SearchItems", {QVariant::fromValue(attributes)});
    if (found.type() == QDBusMessage::ErrorMessage) {
        *error = "No se pudo consultar el llavero.";
        return {};
    }
    const auto open = qdbus_cast<QList<QDBusObjectPath>>(found.arguments().value(0));
    const auto locked = qdbus_cast<QList<QDBusObjectPath>>(found.arguments().value(1));
    if (!open.isEmpty() || !locked.isEmpty()) {
        const QString item = (open.isEmpty() ? locked : open).first().path();
        if (open.isEmpty() && !unlock(item)) {
            *error = "El llavero está bloqueado.";
            return {};
        }
        const auto r = call(item, "Item", "GetSecret", {QVariant::fromValue(session)});
        const QByteArray key = r.arguments().isEmpty() ? QByteArray() : qdbus_cast<Secret>(r.arguments().first()).value;
        // Nunca se reemplaza una clave ilegible: dejaría las contraseñas sin abrir.
        if (key.size() != 32)
            *error = "La clave guardada en el llavero no es válida.";
        return key.size() == 32 ? key : QByteArray();
    }

    QString collection = qdbus_cast<QDBusObjectPath>(call(kRoot, "Service", "ReadAlias", {"default"}).arguments().value(0)).path();
    if (collection.isEmpty() || collection == "/") {
        const auto r = call(kRoot, "Service", "CreateCollection",
                            {QVariantMap{{"org.freedesktop.Secret.Collection.Label", "Login"}}, "default"});
        collection = r.arguments().value(0).value<QDBusObjectPath>().path();
        const QString prompt = r.arguments().value(1).value<QDBusObjectPath>().path();
        if (collection == "/" && !prompt.isEmpty() && prompt != "/") {
            PromptWaiter w;
            if (w.run(prompt))
                collection = w.result.value<QDBusObjectPath>().path();
        }
    }
    if (collection.isEmpty() || collection == "/" || !unlock(collection)) {
        *error = "El llavero está bloqueado.";
        return {};
    }
    const QByteArray key = newKey();
    const QVariantMap properties{{"org.freedesktop.Secret.Item.Label", "Clave de contraseñas de Bandyt"},
                                 {"org.freedesktop.Secret.Item.Attributes", QVariant::fromValue(attributes)}};
    const auto created = call(collection, "Collection", "CreateItem",
                              {properties, QVariant::fromValue(Secret{session, {}, key, "application/octet-stream"}), false});
    if (created.type() == QDBusMessage::ErrorMessage) {
        *error = "No se pudo guardar la clave en el llavero.";
        return {};
    }
    const QString prompt = created.arguments().value(1).value<QDBusObjectPath>().path();
    if (prompt != "/" && !PromptWaiter().run(prompt)) {
        *error = "No autorizaste a guardar la clave en el llavero.";
        return {};
    }
    return key;
}
#include "KeyStore.moc"
#endif
