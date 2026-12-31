#pragma once
#include "Database.h"
#include <QAbstractListModel>

class HistoryStore;

// Accesos de la página de inicio: primero los fijados por el usuario y,
// hasta completar, los sitios más visitados.
class TileModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Role { Id = Qt::UserRole + 1, Url, Title, Icon, Pinned };
    TileModel(Database *db, HistoryStore *history, QObject *parent = nullptr);
    int rowCount(const QModelIndex &p = {}) const override { return p.isValid() ? 0 : int(m_rows.size()); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void refresh();
    Q_INVOKABLE bool add(const QString &title, const QString &url);
    Q_INVOKABLE bool edit(qint64 id, const QString &title, const QString &url);
    Q_INVOKABLE void remove(qint64 id);

private:
    struct Row { qint64 id; QString url, title, icon; bool pinned; };
    Database *m_db;
    HistoryStore *m_history;
    QList<Row> m_rows;
};
