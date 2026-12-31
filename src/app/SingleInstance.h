#pragma once
#include <QLocalServer>
#include <QObject>

// Un solo Bandyt por perfil: abrir otro le pasa la dirección al que ya está.
class SingleInstance : public QObject
{
    Q_OBJECT
public:
    explicit SingleInstance(const QString &dataDir, QObject *parent = nullptr);
    // true si había otra instancia y recibió el mensaje.
    bool forward(const QStringList &message);
    void listen();

signals:
    void received(const QStringList &message);

private:
    QString m_name;
    QLocalServer m_server;
};
