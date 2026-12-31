#pragma once
#include "Database.h"
#include <QAbstractListModel>
#include <QUrl>
#include <functional>

// Contraseñas guardadas, cifradas con AES-256-GCM. La clave maestra la da el
// llavero del sistema y se pide recién cuando hace falta.
class Vault : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int revision READ revision NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    // Sin llavero en el sistema se usa una clave maestra: "create", "enter" o vacío si no hace falta.
    Q_PROPERTY(QString master READ master NOTIFY errorChanged)
public:
    using KeySource = std::function<QByteArray(QString *error)>;
    Vault(Database *db, KeySource source, const QString &masterFile = {}, QObject *parent = nullptr);
    ~Vault() override;

    int revision() const { return m_revision; }
    QString error() const { return m_error; }
    QString master() const { return m_master; }
    Database *db() const { return m_db; }

    // Pide la clave si todavía no está.
    Q_INVOKABLE bool unlock();
    Q_INVOKABLE QVariantList loginsFor(const QString &origin) const; // [{id, username}]
    Q_INVOKABLE QString password(qint64 id);
    // "new", "changed", "same" o "never"
    Q_INVOKABLE QString compare(const QString &origin, const QString &user, const QString &password);
    Q_INVOKABLE bool save(const QString &origin, const QString &user, const QString &password);
    Q_INVOKABLE void remove(qint64 id);
    Q_INVOKABLE void neverFor(const QString &origin);
    Q_INVOKABLE QStringList neverList() const;
    Q_INVOKABLE void allowAgain(const QString &origin);
    Q_INVOKABLE int importCsv(const QUrl &file);
    // {total, reused, weak}: se calcula en memoria y no se guarda.
    Q_INVOKABLE QVariantMap review();
    Q_INVOKABLE static QString generate();
    // Crea la clave maestra o abre la bóveda con ella.
    Q_INVOKABLE bool useMaster(const QString &password);
    // Copia cifrada con una frase, para pasar contraseñas y marcadores a otro equipo.
    Q_INVOKABLE bool exportBackup(const QUrl &file, const QString &phrase);
    // {passwords, bookmarks: [{url, title, folder}]} o vacío si la frase o el archivo no sirven.
    Q_INVOKABLE QVariantMap importBackup(const QUrl &file, const QString &phrase);

    static QByteArray seal(const QByteArray &key, const QByteArray &plain, const QByteArray &bound);
    static QByteArray open(const QByteArray &key, const QByteArray &sealed, const QByteArray &bound, bool *ok);
    static QByteArray derive(const QString &password, const QByteArray &salt);
    static QList<QStringList> parseCsv(const QString &text);

signals:
    void changed();
    void errorChanged();

private:
    void touch() { ++m_revision; emit changed(); }
    Database *m_db;
    KeySource m_source;
    QByteArray m_key;
    QString m_error, m_masterFile, m_master;
    int m_revision = 0;
};

class VaultModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString query MEMBER m_query WRITE setQuery NOTIFY queryChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
public:
    enum Role { Id = Qt::UserRole + 1, Origin, Username, Icon };
    explicit VaultModel(QObject *parent = nullptr);
    static void setVault(Vault *v) { s_vault = v; }
    void setQuery(const QString &q) { if (q != m_query) { m_query = q; emit queryChanged(); reload(); } }
    int count() const { return int(m_rows.size()); }
    int rowCount(const QModelIndex &p = {}) const override { return p.isValid() ? 0 : count(); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

signals:
    void queryChanged();
    void countChanged();

private:
    void reload();
    struct Row { qint64 id; QString origin, username, icon; };
    static Vault *s_vault;
    QList<Row> m_rows;
    QString m_query;
};
