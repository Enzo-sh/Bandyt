#pragma once
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <functional>

class BookmarkStore;
class QHostAddress;
class QTcpServer;
class QTcpSocket;
class QUdpSocket;

// Sincroniza marcadores y pestañas con Bandyt en el teléfono, por la red de la casa y sin
// servidores de nadie. Cada teléfono tiene su clave; todo viaja cifrado con AES-256-GCM.
// Solo se abre un puerto mientras haya un teléfono vinculado o se esté vinculando uno.
class Sync : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList devices READ devices NOTIFY changed) // [{id, name, seen, tabs, waiting}]
    Q_PROPERTY(QStringList code READ code NOTIFY pairingChanged)  // filas del QR; vacío si no se está vinculando
    Q_PROPERTY(QString link READ link NOTIFY pairingChanged)
    Q_PROPERTY(QString problem READ problem NOTIFY pairingChanged)
    Q_PROPERTY(QString name READ name WRITE setName NOTIFY changed)
public:
    using Tabs = std::function<QJsonArray()>; // [{u, t}] de las ventanas normales
    Sync(const QString &path, BookmarkStore *bookmarks, Tabs tabs, QObject *parent = nullptr);
    ~Sync() override;

    QVariantList devices() const;
    QStringList code() const;
    QString link() const { return m_link; }
    QString problem() const { return m_problem; }
    QString name() const { return m_name; }
    void setName(const QString &name);
    int port() const;

    Q_INVOKABLE void startPairing();
    Q_INVOKABLE void stopPairing();
    Q_INVOKABLE void answer(bool accept); // a la última vinculación pedida
    Q_INVOKABLE void remove(const QString &id);
    Q_INVOKABLE bool send(const QString &id, const QString &url, const QString &title);

    // Une los marcadores del teléfono con los propios: por dirección gana el cambio más
    // nuevo, también si es un borrado. Devuelve lo que al teléfono le falta.
    static QJsonArray merge(BookmarkStore *store, const QJsonArray &remote, qint64 offset);

signals:
    void changed();
    void pairingChanged();
    void pairRequested(const QString &name);
    void paired(const QString &name);
    void arrived(const QString &url, const QString &title, const QString &from);

private:
    void listen();
    void accept();
    void handle(QTcpSocket *s, const QByteArray &method, const QByteArray &path, const QByteArray &body);
    void pair(QTcpSocket *s, const QJsonObject &o);
    void sync(QTcpSocket *s, const QJsonObject &o);
    static void reply(QTcpSocket *s, int status, const QByteArray &body, const QByteArray &type = "application/json");
    void save() const;
    static QString address();

    QString m_path, m_id, m_name, m_link, m_problem;
    QJsonArray m_devices;
    BookmarkStore *m_bookmarks;
    Tabs m_tabs;
    QTcpServer *m_server = nullptr;
    QUdpSocket *m_finder = nullptr;
    QHash<QTcpSocket *, QByteArray> m_buffers;
    QByteArray m_once; // clave de un solo uso del QR
    QTimer m_onceTimer;
    QPointer<QTcpSocket> m_asking;
    QJsonObject m_candidate;
};
