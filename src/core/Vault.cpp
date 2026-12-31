#include "Vault.h"
#include "UrlTools.h"
#include <QCryptographicHash>
#include <QDateTime>
#include <QFile>
#include <QHash>
#include <QSet>
#include <QRandomGenerator>
#include <memory>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

Vault *VaultModel::s_vault = nullptr;
static constexpr int kNonce = 12, kTag = 16;
using Cipher = std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)>;
static const unsigned char *u(const QByteArray &b) { return reinterpret_cast<const unsigned char *>(b.constData()); }
static unsigned char *u(char *p) { return reinterpret_cast<unsigned char *>(p); }

Vault::Vault(Database *db, KeySource source, const QString &masterFile, QObject *parent)
    : QObject(parent), m_db(db), m_source(std::move(source)), m_masterFile(masterFile) {}

Vault::~Vault()
{
    if (!m_key.isEmpty())
        OPENSSL_cleanse(m_key.data(), size_t(m_key.size()));
}

// Formato: número único (12) + cifrado + sello (16). "bound" ata el dato a su sitio
// y usuario: una fila copiada a otro origen no se puede abrir.
QByteArray Vault::seal(const QByteArray &key, const QByteArray &plain, const QByteArray &bound)
{
    QByteArray out(kNonce + plain.size() + kTag, Qt::Uninitialized);
    QRandomGenerator::system()->generate(reinterpret_cast<quint32 *>(out.data()), reinterpret_cast<quint32 *>(out.data() + kNonce));
    Cipher c(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
    int n = 0;
    const bool ok = EVP_EncryptInit_ex(c.get(), EVP_aes_256_gcm(), nullptr, u(key), u(out))
        && EVP_EncryptUpdate(c.get(), nullptr, &n, u(bound), int(bound.size()))
        && EVP_EncryptUpdate(c.get(), u(out.data() + kNonce), &n, u(plain), int(plain.size()))
        && EVP_EncryptFinal_ex(c.get(), u(out.data() + kNonce + n), &n)
        && EVP_CIPHER_CTX_ctrl(c.get(), EVP_CTRL_GCM_GET_TAG, kTag, out.data() + out.size() - kTag);
    return ok ? out : QByteArray();
}

QByteArray Vault::open(const QByteArray &key, const QByteArray &sealed, const QByteArray &bound, bool *ok)
{
    *ok = false;
    if (sealed.size() < kNonce + kTag || key.size() != 32)
        return {};
    QByteArray out(sealed.size() - kNonce - kTag, Qt::Uninitialized);
    QByteArray tag = sealed.right(kTag);
    Cipher c(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
    int n = 0;
    unsigned char rest[16];
    *ok = EVP_DecryptInit_ex(c.get(), EVP_aes_256_gcm(), nullptr, u(key), u(sealed))
        && EVP_DecryptUpdate(c.get(), nullptr, &n, u(bound), int(bound.size()))
        && EVP_DecryptUpdate(c.get(), u(out.data()), &n, u(sealed) + kNonce, int(out.size()))
        && EVP_CIPHER_CTX_ctrl(c.get(), EVP_CTRL_GCM_SET_TAG, kTag, tag.data())
        && EVP_DecryptFinal_ex(c.get(), rest, &n) > 0;
    return *ok ? out : QByteArray();
}

static QByteArray binding(const QString &origin, const QString &user) { return (origin + '\n' + user).toUtf8(); }

bool Vault::unlock()
{
    if (!m_key.isEmpty())
        return true;
    QString error, master;
    if (!m_masterFile.isEmpty() && QFile::exists(m_masterFile)) {
        master = "enter";
        error = "Escribí tu clave maestra.";
    } else {
        m_key = m_source(&error);
        if (m_key.size() != 32)
            m_key.clear();
        // Con contraseñas ya cifradas por el llavero, otra clave no las abriría.
        auto q = m_db->query("SELECT 1 FROM logins LIMIT 1");
        if (m_key.isEmpty() && !m_masterFile.isEmpty() && !q.next())
            master = "create";
    }
    if (error != m_error || master != m_master) {
        m_error = error;
        m_master = master;
        emit errorChanged();
    }
    return !m_key.isEmpty();
}

QByteArray Vault::derive(const QString &password, const QByteArray &salt)
{
    // scrypt con 64 MB: probar claves de a millones sale caro.
    QByteArray key(32, Qt::Uninitialized);
    const QByteArray p = password.normalized(QString::NormalizationForm_KC).toUtf8();
    const bool ok = salt.size() >= 16 && EVP_PBE_scrypt(p.constData(), size_t(p.size()), u(salt), size_t(salt.size()), 1 << 16, 8, 1, 128u << 20, u(key.data()), 32);
    return ok ? key : QByteArray();
}

static QByteArray randomBytes(int n)
{
    QByteArray b((n + 3) / 4 * 4, Qt::Uninitialized);
    QRandomGenerator::system()->generate(reinterpret_cast<quint32 *>(b.data()), reinterpret_cast<quint32 *>(b.data() + b.size()));
    return b.left(n);
}

bool Vault::useMaster(const QString &password)
{
    const auto fail = [this](const QString &why) { m_error = why; emit errorChanged(); return false; };
    if (m_masterFile.isEmpty())
        return false;
    QFile f(m_masterFile);
    if (f.exists()) {
        const auto o = f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
        bool ok = false;
        const QByteArray key = open(derive(password, QByteArray::fromBase64(o["sal"].toString().toLatin1())),
                                    QByteArray::fromBase64(o["clave"].toString().toLatin1()), "bandyt-maestra", &ok);
        if (!ok || key.size() != 32)
            return fail("Esa no es la clave maestra.");
        m_key = key;
    } else {
        if (password.size() < 8)
            return fail("Usá al menos 8 caracteres.");
        // La clave que cifra es aleatoria; la maestra solo la protege.
        const QByteArray salt = randomBytes(16), key = randomBytes(32), wrapped = seal(derive(password, salt), key, "bandyt-maestra");
        QSaveFile out(m_masterFile);
        const QByteArray text = QJsonDocument(QJsonObject{{"sal", QString::fromLatin1(salt.toBase64())}, {"clave", QString::fromLatin1(wrapped.toBase64())}}).toJson();
        if (wrapped.isEmpty() || !out.open(QIODevice::WriteOnly) || !out.setPermissions(QFile::ReadOwner | QFile::WriteOwner) || out.write(text) != text.size() || !out.commit())
            return fail("No se pudo guardar la clave maestra.");
        m_key = key;
    }
    m_error.clear();
    m_master.clear();
    emit errorChanged();
    return true;
}

bool Vault::exportBackup(const QUrl &file, const QString &phrase)
{
    if (phrase.size() < 8 || !unlock())
        return false;
    QJsonArray logins, marks;
    auto q = m_db->query("SELECT id,origin,username FROM logins");
    while (q.next())
        logins << QJsonObject{{"sitio", q.value(1).toString()}, {"usuario", q.value(2).toString()}, {"clave", password(q.value(0).toLongLong())}};
    auto m = m_db->query("SELECT url,title,folder FROM bookmarks ORDER BY id");
    while (m.next())
        marks << QJsonObject{{"url", m.value(0).toString()}, {"titulo", m.value(1).toString()}, {"carpeta", m.value(2).toString()}};
    const QByteArray plain = QJsonDocument(QJsonObject{{"contrasenas", logins}, {"marcadores", marks}}).toJson(QJsonDocument::Compact);
    const QByteArray salt = randomBytes(16), sealed = seal(derive(phrase, salt), plain, "bandyt-copia-1");
    QSaveFile out(file.toLocalFile());
    const QByteArray text = QJsonDocument(QJsonObject{{"formato", "bandyt-copia"}, {"version", 1}, {"sal", QString::fromLatin1(salt.toBase64())},
                                                      {"datos", QString::fromLatin1(sealed.toBase64())}}).toJson();
    return !sealed.isEmpty() && out.open(QIODevice::WriteOnly) && out.write(text) == text.size() && out.commit();
}

QVariantMap Vault::importBackup(const QUrl &file, const QString &phrase)
{
    QFile f(file.toLocalFile());
    if (!f.open(QIODevice::ReadOnly) || f.size() > 64 * 1024 * 1024 || !unlock())
        return {};
    const auto o = QJsonDocument::fromJson(f.readAll()).object();
    bool ok = false;
    const QByteArray plain = o["formato"] == "bandyt-copia"
        ? open(derive(phrase, QByteArray::fromBase64(o["sal"].toString().toLatin1())), QByteArray::fromBase64(o["datos"].toString().toLatin1()), "bandyt-copia-1", &ok) : QByteArray();
    if (!ok)
        return {};
    const auto data = QJsonDocument::fromJson(plain).object();
    int added = 0;
    m_db->transaction();
    for (const auto &v : data["contrasenas"].toArray()) {
        const QUrl site(v.toObject()["sitio"].toString());
        if (site.scheme() == "https" || site.scheme() == "http")
            added += save(UrlTools::origin(site), v.toObject()["usuario"].toString(), v.toObject()["clave"].toString());
    }
    m_db->commit();
    QVariantList marks;
    for (const auto &v : data["marcadores"].toArray())
        marks << QVariantMap{{"url", v.toObject()["url"].toString()}, {"title", v.toObject()["titulo"].toString()}, {"folder", v.toObject()["carpeta"].toString()}};
    return {{"passwords", added}, {"bookmarks", marks}};
}

QVariantList Vault::loginsFor(const QString &origin) const
{
    QVariantList out;
    auto q = m_db->query("SELECT id,username FROM logins WHERE origin=? ORDER BY changed DESC", {origin});
    while (q.next())
        out << QVariantMap{{"id", q.value(0)}, {"username", q.value(1)}};
    return out;
}

QString Vault::password(qint64 id)
{
    if (!unlock())
        return {};
    auto q = m_db->query("SELECT origin,username,secret FROM logins WHERE id=?", {id});
    if (!q.next())
        return {};
    bool ok = false;
    return QString::fromUtf8(open(m_key, q.value(2).toByteArray(), binding(q.value(0).toString(), q.value(1).toString()), &ok));
}

QString Vault::compare(const QString &origin, const QString &user, const QString &pass)
{
    auto never = m_db->query("SELECT 1 FROM login_never WHERE origin=?", {origin});
    if (never.next())
        return "never";
    auto q = m_db->query("SELECT id FROM logins WHERE origin=? AND username=?", {origin, user});
    if (!q.next())
        return "new";
    if (!unlock()) // sin abrir la bóveda no se sabe si cambió
        return "same";
    return password(q.value(0).toLongLong()) == pass ? "same" : "changed";
}

bool Vault::save(const QString &origin, const QString &user, const QString &pass)
{
    if (origin.isEmpty() || pass.isEmpty() || !unlock())
        return false;
    const QByteArray sealed = seal(m_key, pass.toUtf8(), binding(origin, user));
    if (sealed.isEmpty())
        return false;
    m_db->query("INSERT INTO logins(origin,username,secret,changed) VALUES(?,?,?,?) ON CONFLICT(origin,username)"
                " DO UPDATE SET secret=excluded.secret, changed=excluded.changed",
                {origin, user.isNull() ? QString("") : user, sealed, QDateTime::currentMSecsSinceEpoch()});
    touch();
    return true;
}

void Vault::remove(qint64 id)
{
    m_db->query("DELETE FROM logins WHERE id=?", {id});
    touch();
}

void Vault::neverFor(const QString &origin)
{
    m_db->query("INSERT OR IGNORE INTO login_never(origin) VALUES(?)", {origin});
    touch();
}

void Vault::allowAgain(const QString &origin)
{
    m_db->query("DELETE FROM login_never WHERE origin=?", {origin});
    touch();
}

QStringList Vault::neverList() const
{
    QStringList out;
    auto q = m_db->query("SELECT origin FROM login_never ORDER BY origin");
    while (q.next())
        out << q.value(0).toString();
    return out;
}

QList<QStringList> Vault::parseCsv(const QString &text)
{
    QList<QStringList> rows;
    QStringList row;
    QString cell;
    bool quoted = false;
    const auto endRow = [&] {
        row << cell;
        cell.clear();
        if (row.size() > 1 || !row.first().isEmpty())
            rows << row;
        row.clear();
    };
    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar c = text[i];
        if (quoted) {
            if (c == '"' && i + 1 < text.size() && text[i + 1] == '"') { cell += '"'; ++i; }
            else if (c == '"') quoted = false;
            else cell += c;
        } else if (c == '"') quoted = true;
        else if (c == ',') { row << cell; cell.clear(); }
        else if (c == '\n') endRow();
        else if (c != '\r') cell += c;
    }
    if (!cell.isEmpty() || !row.isEmpty())
        endRow();
    return rows;
}

int Vault::importCsv(const QUrl &file)
{
    // Formato que exportan Chrome, Brave, Edge y Firefox: encabezado con url, username y password.
    QFile f(file.toLocalFile());
    if (!f.open(QIODevice::ReadOnly) || f.size() > 32 * 1024 * 1024 || !unlock())
        return -1;
    QString text = QString::fromUtf8(f.readAll());
    if (text.startsWith(QChar(0xfeff)))
        text.remove(0, 1);
    const auto rows = parseCsv(text);
    if (rows.isEmpty())
        return -1;
    const qsizetype url = rows[0].indexOf("url"), user = rows[0].indexOf("username"), pass = rows[0].indexOf("password");
    if (url < 0 || user < 0 || pass < 0)
        return -1;
    int added = 0;
    m_db->transaction();
    for (qsizetype i = 1; i < rows.size(); ++i) {
        const QUrl address(rows[i].value(url));
        if ((address.scheme() == "https" || address.scheme() == "http") && !address.host().isEmpty()
            && save(UrlTools::origin(address), rows[i].value(user), rows[i].value(pass)))
            ++added;
    }
    m_db->commit();
    return added;
}

QVariantMap Vault::review()
{
    int total = 0, weak = 0, reused = 0;
    if (!unlock())
        return {};
    QHash<QByteArray, int> seen;
    auto q = m_db->query("SELECT origin,username,secret FROM logins");
    while (q.next()) {
        bool ok = false;
        const QByteArray p = open(m_key, q.value(2).toByteArray(), binding(q.value(0).toString(), q.value(1).toString()), &ok);
        if (!ok)
            continue;
        ++total;
        const QSet<char> distinct(p.begin(), p.end());
        weak += p.size() < 10 || distinct.size() < 6;
        ++seen[QCryptographicHash::hash(p, QCryptographicHash::Sha256)];
    }
    for (const int n : std::as_const(seen))
        reused += n > 1 ? n : 0;
    return {{"total", total}, {"weak", weak}, {"reused", reused}};
}

QString Vault::generate()
{
    // 20 símbolos sin caracteres confundibles, con al menos uno de cada clase.
    static const QStringList sets{"ABCDEFGHJKLMNPQRSTUVWXYZ", "abcdefghijkmnopqrstuvwxyz", "23456789", "-_.!*+"};
    const QString all = sets.join(QString());
    auto *rng = QRandomGenerator::system();
    QString out;
    for (const QString &s : sets)
        out += s[rng->bounded(int(s.size()))];
    while (out.size() < 20)
        out += all[rng->bounded(int(all.size()))];
    for (int i = int(out.size()) - 1; i > 0; --i)
        std::swap(out[i], out[rng->bounded(i + 1)]);
    return out;
}

VaultModel::VaultModel(QObject *parent) : QAbstractListModel(parent)
{
    connect(s_vault, &Vault::changed, this, &VaultModel::reload);
    reload();
}

void VaultModel::reload()
{
    QString sql = "SELECT l.id,l.origin,l.username,coalesce((SELECT icon FROM urls WHERE icon<>'' AND url LIKE l.origin||'/%' LIMIT 1),'') FROM logins l";
    QVariantList args;
    if (!m_query.trimmed().isEmpty()) {
        sql += " WHERE l.origin LIKE ? ESCAPE '\\' OR l.username LIKE ? ESCAPE '\\'";
        args << UrlTools::likePattern(m_query.trimmed()) << UrlTools::likePattern(m_query.trimmed());
    }
    beginResetModel();
    m_rows.clear();
    auto q = s_vault->db()->query(sql + " ORDER BY replace(replace(l.origin,'https://',''),'www.',''), l.username", args);
    while (q.next())
        m_rows << Row{q.value(0).toLongLong(), q.value(1).toString(), q.value(2).toString(), q.value(3).toString()};
    endResetModel();
    emit countChanged();
}

QVariant VaultModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= count())
        return {};
    const Row &r = m_rows[index.row()];
    switch (role) {
    case Id: return r.id;
    case Origin: return r.origin;
    case Username: return r.username;
    case Icon: return r.icon;
    }
    return {};
}

QHash<int, QByteArray> VaultModel::roleNames() const
{
    return {{Id, "loginId"}, {Origin, "origin"}, {Username, "username"}, {Icon, "iconSource"}};
}
