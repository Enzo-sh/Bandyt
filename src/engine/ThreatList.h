#pragma once
#include <QDateTime>
#include <QNetworkAccessManager>
#include <QObject>
#include <QTimer>
#include <QVector>

// Sitios conocidos de malware y phishing. La lista se baja entera una vez por día
// y se consulta en el equipo: ninguna dirección visitada sale de Bandyt.
class ThreatList : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
public:
    explicit ThreatList(const QString &dataDir, QObject *parent = nullptr);
    int count() const { return int(m_hashes.size()); }
    QString status() const;
    void setEnabled(bool enabled);
    bool enabled() const { return m_enabled; }
    Q_INVOKABLE bool matches(const QString &host) const;
    Q_INVOKABLE void update();
    // Devuelve cuántos dominios tiene un texto de lista.
    int load(const QByteArray &text);

signals:
    void changed();

private:
    void fetch(int index);
    void openCache();
    QString m_path;
    QVector<quint64> m_hashes; // ordenado; 8 bytes por dominio en vez de su texto
    QByteArray m_incoming;
    QDateTime m_updated;
    QNetworkAccessManager m_net;
    QTimer m_timer;
    bool m_enabled = false, m_busy = false, m_failed = false;
};
