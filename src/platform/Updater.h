#pragma once
#include <QObject>
#include <QProcess>
#include <QTimer>

class Settings;

// Mantiene al día el motor web, que es lo que recibe correcciones de seguridad.
// El trabajo lo hace scripts/motor.py en otro proceso y con prioridad baja; el
// motor nuevo se usa recién al reabrir Bandyt.
class Updater : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool supported READ supported CONSTANT)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
public:
    explicit Updater(QObject *parent = nullptr);
    ~Updater() override;
    bool supported() const { return !m_base.isEmpty(); }
    bool busy() const { return m_process.state() != QProcess::NotRunning; }
    bool ready() const { return m_ready; }
    QString status() const;
    // Revisa una vez por día, un rato después de abrir.
    void schedule(bool enabled);
    Q_INVOKABLE void check();

signals:
    void changed();
    void updated();

private:
    qint64 lastCheck() const;
    QString m_base, m_error;
    QProcess m_process;
    QTimer m_timer;
    bool m_ready = false;
};
