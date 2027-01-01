#pragma once
#include "Database.h"
#include "Importer.h"
#include <QAbstractListModel>
#include <QUrl>
#include <QVariantList>

// Escritura y consulta del historial. No sabe nada de la interfaz.
class HistoryStore : public QObject
{
    Q_OBJECT
public:
    explicit HistoryStore(Database *db, QObject *parent = nullptr) : QObject(parent), m_db(db) {}

    Q_INVOKABLE void addVisit(const QUrl &url, const QString &title);
    Q_INVOKABLE void setTitle(const QUrl &url, const QString &title);
    Q_INVOKABLE void setIcon(const QUrl &url, const QString &icon);
    Q_INVOKABLE QString iconFor(const QString &url) const;
    Q_INVOKABLE void removeVisit(qint64 visitId);
    void removeUrl(const QString &url);
    // ---- Texto de las páginas, para buscar por lo que decían. No sale del equipo. ----
    Q_INVOKABLE void setText(const QUrl &url, const QString &text);
    Q_INVOKABLE QString textOf(const QUrl &url) const;
    Q_INVOKABLE void forgetTexts(const QString &host = {}); // de un sitio, o todos
    Q_INVOKABLE int textCount() const;
    // Palabras sueltas a consulta de texto completo: todas, y la escritura puede estar a medias.
    static QString matchQuery(const QString &words);
    // sinceMs = 0 borra todo.
    Q_INVOKABLE void clearSince(qint64 sinceMs);
    Q_INVOKABLE QVariantList topSites(int limit) const;
    // Visitas de otro navegador. Repetir la importación no las duplica.
    int addMany(const QList<Importer::Visit> &visits);
    Database *db() const { return m_db; }

    static bool isRecordable(const QUrl &url);

signals:
    void changed();
    void visitAdded();

private:
    Database *m_db;
};

// Lista paginada para la página de historial.
class HistoryModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
public:
    enum Role { VisitId = Qt::UserRole + 1, Url, Title, Host, Icon, Time, Day, Excerpt };
    explicit HistoryModel(QObject *parent = nullptr);
    static void setStore(HistoryStore *store) { s_store = store; }

    QString query() const { return m_query; }
    void setQuery(const QString &q);
    int count() const { return int(m_rows.size()); }

    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : count(); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    bool canFetchMore(const QModelIndex &) const override { return m_more; }
    void fetchMore(const QModelIndex &) override;
    Q_INVOKABLE void remove(int row);
    Q_INVOKABLE void reload();

signals:
    void queryChanged();
    void countChanged();

private:
    struct Row { qint64 id; QString url, title, icon; qint64 at; QString excerpt; };
    static QString dayLabel(qint64 at);
    static HistoryStore *s_store;
    QList<Row> m_rows;
    QString m_query;
    bool m_more = true;
};
