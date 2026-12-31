#include "SingleInstance.h"
#include <QCryptographicHash>
#include <QDataStream>
#include <QLocalSocket>

SingleInstance::SingleInstance(const QString &dataDir, QObject *parent) : QObject(parent)
{
    m_name = "bandyt-" + QCryptographicHash::hash(dataDir.toUtf8(), QCryptographicHash::Sha256).toHex().left(16);
}

bool SingleInstance::forward(const QStringList &message)
{
    QLocalSocket s;
    s.connectToServer(m_name);
    if (!s.waitForConnected(400))
        return false;
    QDataStream out(&s);
    out << message;
    s.flush();
    // La respuesta confirma que la otra instancia está viva y no colgada.
    return s.waitForBytesWritten(1000) && s.waitForReadyRead(3000);
}

void SingleInstance::listen()
{
    m_server.setSocketOptions(QLocalServer::UserAccessOption);
    if (!m_server.listen(m_name)) {
        QLocalServer::removeServer(m_name); // quedó de un cierre brusco
        m_server.listen(m_name);
    }
    connect(&m_server, &QLocalServer::newConnection, this, [this] {
        while (auto *s = m_server.nextPendingConnection()) {
            connect(s, &QLocalSocket::disconnected, s, &QObject::deleteLater);
            connect(s, &QLocalSocket::readyRead, this, [this, s] {
                QDataStream in(s);
                in.startTransaction();
                QStringList message;
                in >> message;
                if (!in.commitTransaction())
                    return;
                s->write("ok");
                s->flush();
                emit received(message);
            });
        }
    });
}
