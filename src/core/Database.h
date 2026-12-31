#pragma once
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QString>

// Una única base SQLite (WAL) para historial, marcadores, descargas y permisos.
class Database
{
public:
    explicit Database(const QString &path);
    ~Database();
    bool isOpen() const { return m_db.isOpen(); }
    QSqlQuery query(const QString &sql, const QVariantList &args = {}) const;
    bool transaction() { return m_db.transaction(); }
    bool commit() { return m_db.commit(); }

private:
    void migrate();
    QString m_name;
    QSqlDatabase m_db;
};
