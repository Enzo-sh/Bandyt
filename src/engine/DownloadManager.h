#pragma once
#include "Database.h"
#include <QAbstractListModel>
#include <QPointer>
#include <QUrl>
#include <QWebEngineDownloadRequest>

class Settings;

class DownloadManager : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int active READ active NOTIFY activeChanged)
    Q_PROPERTY(double progress READ progress NOTIFY progressChanged)
    Q_PROPERTY(QString directory READ directory NOTIFY directoryChanged)
public:
    enum Role { Id = Qt::UserRole + 1, Name, Path, Url, State, Received, Total, Fraction, Detail, Exists };
    DownloadManager(Database *db, Settings *settings, QObject *parent = nullptr);

    int count() const { return int(m_items.size()); }
    int active() const;
    double progress() const;
    QString directory() const;
    Q_INVOKABLE QUrl directoryUrl() const { return QUrl::fromLocalFile(directory()); }
    int rowCount(const QModelIndex &p = {}) const override { return p.isValid() ? 0 : count(); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    // Llega desde el perfil del motor. Las privadas no se anotan en la base.
    void take(QWebEngineDownloadRequest *request, bool isPrivate);

    Q_INVOKABLE void pause(qint64 id);
    Q_INVOKABLE void resume(qint64 id);
    Q_INVOKABLE void cancel(qint64 id);
    // Archivos que pueden ejecutar código: quedan retenidos hasta decidir.
    Q_INVOKABLE void keep(qint64 id);
    Q_INVOKABLE void discard(qint64 id);
    static bool isRisky(const QString &name);
    Q_INVOKABLE void removeEntry(qint64 id);
    Q_INVOKABLE void clearFinished();
    Q_INVOKABLE void chooseLocation(qint64 id, const QUrl &file);
    void cancelAll();

    static QString freePath(const QString &dir, const QString &name, const QStringList &taken = {});
    static QString safeName(const QString &name);

signals:
    void countChanged();
    void activeChanged();
    void progressChanged();
    void directoryChanged();
    void started(const QString &name);
    void finished(qint64 id, const QString &name, bool ok);
    void riskFound(qint64 id, const QString &name);
    void locationNeeded(qint64 id, const QUrl &suggested);

private:
    struct Item {
        qint64 id = 0;
        QString path, target; // target: destino elegido mientras se descarga
        QString url, mime, state;
        qint64 total = 0, received = 0;
        double speed = 0;
        qint64 tickAt = 0, tickBytes = 0;
        bool isPrivate = false;
        QPointer<QWebEngineDownloadRequest> request;
    };
    int rowOf(qint64 id) const;
    void onState(qint64 id);
    void onBytes(qint64 id);
    void store(const Item &item);
    void touch(int row);
    QString detail(const Item &item) const;
    Database *m_db;
    Settings *m_settings;
    QList<Item> m_items;
    qint64 m_nextId = 1;
};
