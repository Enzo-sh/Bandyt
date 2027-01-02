#include "SingleInstance.h"
#include <QCryptographicHash>
#include <QDataStream>
#include <QFileInfo>
#include <QLocalSocket>

SingleInstance::SingleInstance(const QString &dataDir, QObject *parent) : QObject(parent)
{
    m_name = "bandyt-" + QCryptographicHash::hash(dataDir.toUtf8(), QCryptographicHash::Sha256).toHex().left(16);
#ifdef Q_OS_LINUX
    // Un nombre suelto iría a la carpeta temporal, que puede ser otra para el programa que abre el enlace.
    if (const QString run = qEnvironmentVariable("XDG_RUNTIME_DIR"); run.startsWith('/') && run.size() < 60 && QFileInfo(run).isWritable())
        m_name = run + '/' + m_name;
#endif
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
    // Si flush() ya mandó todo, waitForBytesWritten() no tiene qué esperar y contesta que no.
    if (s.bytesToWrite() > 0 && !s.waitForBytesWritten(1000))
        return false;
    // La respuesta confirma que la otra instancia está viva y no colgada.
    return s.waitForReadyRead(3000);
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
