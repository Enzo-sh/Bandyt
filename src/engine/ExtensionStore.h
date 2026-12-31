#pragma once
#include <QAbstractListModel>
#include <QNetworkAccessManager>
#include <QTimer>
#include <QUrl>
#include <QWebEngineExtensionInfo>
#include <functional>

class QWebEngineExtensionManager;

// Extensiones de Chrome (Manifest V3). El motor las ejecuta; acá se instalan,
// se activan y se quitan.
class ExtensionStore : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
public:
    enum Role { Id = Qt::UserRole + 1, Name, Description, Enabled, Popup, Version, Access };
    explicit ExtensionStore(QWebEngineExtensionManager *manager, const QString &workDir, const QString &stateFile, QObject *parent = nullptr);

    int count() const { return int(m_items.size()); }
    bool busy() const { return m_busy; }
    int rowCount(const QModelIndex &p = {}) const override { return p.isValid() ? 0 : count(); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    // Dirección de Chrome Web Store o identificador de 32 letras.
    Q_INVOKABLE void installFromStore(const QString &reference);
    // Archivo .crx o .zip.
    Q_INVOKABLE void installFile(const QUrl &file);
    // Tras revisar los accesos que pide.
    Q_INVOKABLE void confirmInstall(bool accept);
    Q_INVOKABLE void setEnabled(const QString &id, bool enabled);
    Q_INVOKABLE void remove(const QString &id);
    Q_INVOKABLE static QString idFrom(const QString &reference);

    // Busca versiones nuevas de las que vienen de la tienda. Si una pide más accesos, pregunta.
    Q_INVOKABLE void checkUpdates();
    void schedule(bool enabled);

    // Quita el encabezado CRX3 tras comprobar que la clave corresponde al identificador.
    static QByteArray unpackCrx(const QByteArray &data, const QString &expectedId, QString *error, QByteArray *publicKey = nullptr);
    static QStringList describeAccess(const QJsonObject &manifest);

signals:
    void changed();
    void busyChanged();
    void message(const QString &text);
    void confirmationNeeded(const QString &name, const QStringList &access);

private:
    void prepare(const QByteArray &zip, const QByteArray &publicKey = {}, const QString &updating = {});
    void restoreEnabled();
    void remember(const QString &id, bool enabled);
    void nextUpdate();
    void replaceFiles();
    void finishUpdate(const QString &problem);
    void fetch(const QUrl &url, std::function<void(const QByteArray &)> done);
    void refresh();
    void setBusy(bool b) { if (b != m_busy) { m_busy = b; emit busyChanged(); } }
    QWebEngineExtensionInfo find(const QString &id) const;
    QWebEngineExtensionManager *m_manager;
    QString m_workDir, m_stateFile, m_pending;
    QStringList m_off; // las que apagó el usuario: el motor no lo recuerda
    QNetworkAccessManager m_net;
    QList<QWebEngineExtensionInfo> m_items;
    QTimer m_timer;
    QStringList m_queue;      // identificadores por revisar
    QString m_updating, m_folder; // la que se está actualizando y su carpeta
    bool m_keepDisabled = false, m_busy = false;
};
