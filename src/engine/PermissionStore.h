#pragma once
#include "Database.h"
#include <QAbstractListModel>
#include <QUrl>

class Settings;
class QQuickWebEngineProfile;

// Decisiones de permisos por sitio. Las de ventanas privadas viven solo en memoria.
class PermissionStore : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY changed)
public:
    enum Decision { Ask, Allow, Block };
    Q_ENUM(Decision)
    enum Role { Origin = Qt::UserRole + 1, Type, Label, Allowed };
    PermissionStore(Database *db, Settings *settings, QObject *parent = nullptr);
    void setProfile(QQuickWebEngineProfile *p) { m_profile = p; }

    int count() const { return int(m_rows.size()); }
    int rowCount(const QModelIndex &p = {}) const override { return p.isValid() ? 0 : count(); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    // engineType: QWebEnginePermission::PermissionType
    Q_INVOKABLE QString typeFor(int engineType) const;
    Q_INVOKABLE static QString label(const QString &type);
    Q_INVOKABLE static QString question(const QString &type);
    Q_INVOKABLE static QString icon(const QString &type);
    Q_INVOKABLE int decision(const QUrl &origin, const QString &type) const;
    Q_INVOKABLE void remember(const QUrl &origin, const QString &type, bool allow);
    Q_INVOKABLE void forget(const QString &origin, const QString &type);
    Q_INVOKABLE void forgetAll();
    Q_INVOKABLE QVariantList forOrigin(const QUrl &url) const;

signals:
    void changed();

private:
    struct Row { QString origin, type; bool allowed; };
    void reload();
    void syncEngine(const QString &origin, const QString &type, int decision);
    Database *m_db;
    Settings *m_settings;
    QQuickWebEngineProfile *m_profile = nullptr;
    QList<Row> m_rows;
};
