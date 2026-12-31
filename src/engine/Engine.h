#pragma once
#include <QObject>
#include <QPointer>
#include <QVariantMap>
#include <QQuickWebEngineProfile>
#include "ExtensionStore.h"
#include "RequestFilter.h"
#include "TabModel.h"
#include "ThreatList.h"

class Settings;
class DownloadManager;
class PermissionStore;
class ProcessStats;
class QWebEngineNotification;

// Puerta de entrada al motor web: perfiles, filtro, cookies y suspensión.
class Engine : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QQuickWebEngineProfile *profile READ profile CONSTANT)
    Q_PROPERTY(RequestFilter *filter READ filter CONSTANT)
    Q_PROPERTY(ThreatList *threats READ threats CONSTANT)
    Q_PROPERTY(ExtensionStore *extensions READ extensions CONSTANT)
    Q_PROPERTY(QString chromiumVersion READ chromiumVersion CONSTANT)
    Q_PROPERTY(QString realAgent MEMBER m_realAgent CONSTANT)
    Q_PROPERTY(QString engineVersion READ engineVersion CONSTANT)
public:
    struct Parts { Settings *settings; DownloadManager *downloads; PermissionStore *permissions; ProcessStats *stats; };
    Engine(const Parts &parts, const QString &dataDir, const QString &cacheDir, QObject *parent = nullptr);
    ~Engine() override;

    // Debe llamarse antes de crear QGuiApplication.
    static void configureBeforeStart(const Settings &settings, const QStringList &graphicsFlags, const QStringList &graphicsFeatures);

    QQuickWebEngineProfile *profile() const { return m_profile; }
    RequestFilter *filter() const { return m_filter; }
    ThreatList *threats() const { return m_threats; }
    ExtensionStore *extensions() const { return m_extensions; }
    QString chromiumVersion() const;
    QString engineVersion() const;

    Q_INVOKABLE bool needsRealAgent(const QString &host) const { return RequestFilter::needsRealAgent(host); }

    // Todas las ventanas privadas comparten un perfil en memoria que se destruye
    // al cerrar la última.
    Q_INVOKABLE QQuickWebEngineProfile *acquirePrivate();
    Q_INVOKABLE void releasePrivate();

    Q_INVOKABLE void clearCookies();
    Q_INVOKABLE void clearCache();
    Q_INVOKABLE bool isExcepted(const QString &host) const;
    Q_INVOKABLE void setExcepted(const QString &host, bool excepted);
    // Lista de {id, life} a aplicar en una ventana.
    Q_INVOKABLE QVariantList planSuspension(TabModel *tabs) const;

signals:
    void notificationArrived(const QVariantMap &data);
    void cacheCleared();

private:
    void setup(QQuickWebEngineProfile *profile, bool isPrivate);
    void applySetting(const QString &key);
    QQuickWebEngineProfile *createProfile(const QString &storage, const QString &cache);
    Parts m_p;
    QQuickWebEngineProfile *m_profile;
    QPointer<QQuickWebEngineProfile> m_private;
    int m_privateUsers = 0;
    QString m_realAgent;
    RequestFilter *m_filter;
    ExtensionStore *m_extensions;
    ThreatList *m_threats;
};
