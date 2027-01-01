#pragma once
#include "Database.h"
#include "Importer.h"
#include <QAbstractListModel>
#include <QUrl>
#include <QVariantList>

// Marcadores. La carpeta vacía es la barra de marcadores.
class BookmarkStore : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int revision READ revision NOTIFY changed) // para reevaluar vínculos en QML
public:
    explicit BookmarkStore(Database *db, QObject *parent = nullptr) : QObject(parent), m_db(db) {}
    int revision() const { return m_revision; }

    Q_INVOKABLE qint64 add(const QUrl &url, const QString &title, const QString &folder = {}, const QString &icon = {});
    Q_INVOKABLE bool update(qint64 id, const QString &title, const QString &url, const QString &folder);
    Q_INVOKABLE void remove(qint64 id);
    Q_INVOKABLE void move(qint64 id, int newPosition);
    Q_INVOKABLE bool contains(const QUrl &url) const { return idFor(url) != 0; }
    Q_INVOKABLE qint64 idFor(const QUrl &url) const;
    Q_INVOKABLE QVariantMap entry(qint64 id) const;
    Q_INVOKABLE QStringList folders() const;
    // Agrega los que falten y devuelve cuántos.
    int addMany(const QList<Importer::Mark> &marks);
    // Formato Netscape, el que entienden todos los navegadores.
    Q_INVOKABLE int importHtml(const QUrl &file);
    Q_INVOKABLE bool exportHtml(const QUrl &file) const;
    Database *db() const { return m_db; }
    void refresh() { touch(); } // cambió la base por fuera

signals:
    void changed();

private:
    void touch() { ++m_revision; emit changed(); }
    Database *m_db;
    int m_revision = 0;
};

class BookmarkModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString folder MEMBER m_folder WRITE setFolder NOTIFY filterChanged)
    Q_PROPERTY(bool allFolders MEMBER m_all WRITE setAll NOTIFY filterChanged)
    Q_PROPERTY(QString query MEMBER m_query WRITE setQuery NOTIFY filterChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
public:
    enum Role { Id = Qt::UserRole + 1, Url, Title, Folder, Icon };
    explicit BookmarkModel(QObject *parent = nullptr);
    static void setStore(BookmarkStore *s) { s_store = s; }
    void setFolder(const QString &f) { if (f != m_folder) { m_folder = f; emit filterChanged(); reload(); } }
    void setAll(bool a) { if (a != m_all) { m_all = a; emit filterChanged(); reload(); } }
    void setQuery(const QString &q) { if (q != m_query) { m_query = q; emit filterChanged(); reload(); } }
    int count() const { return int(m_rows.size()); }
    int rowCount(const QModelIndex &p = {}) const override { return p.isValid() ? 0 : count(); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

signals:
    void filterChanged();
    void countChanged();

private:
    void reload();
    struct Row { qint64 id; QString url, title, folder, icon; };
    static BookmarkStore *s_store;
    QList<Row> m_rows;
    QString m_folder, m_query;
    bool m_all = false;
};
