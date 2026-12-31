#pragma once
#include <QObject>
#include <QProcess>
#include <QTimer>

// Mantiene al día el motor web, que es lo que recibe correcciones de seguridad, y
// avisa cuando hay un Bandyt nuevo: ese se instala cuando el usuario lo pide.
// El trabajo lo hace scripts/motor.py en otro proceso y con prioridad baja; el
// motor nuevo se usa recién al reabrir Bandyt.
class Updater : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool supported READ supported CONSTANT)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString newVersion READ newVersion NOTIFY changed)   // vacío si está al día
    Q_PROPERTY(bool installing READ installing NOTIFY changed)
    Q_PROPERTY(bool installed READ installed NOTIFY changed)        // se usa al reabrir
    Q_PROPERTY(QString appStatus READ appStatus NOTIFY changed)
public:
    explicit Updater(QObject *parent = nullptr);
    ~Updater() override;
    bool supported() const { return !m_base.isEmpty(); }
    bool busy() const { return m_process.state() != QProcess::NotRunning; }
    bool ready() const { return m_ready; }
    QString status() const;
    QString newVersion() const { return m_new; }
    bool installing() const { return busy() && m_task == Install; }
    bool installed() const { return m_installed; }
    QString appStatus() const;
    // Revisa una vez por día, un rato después de abrir.
    void schedule(bool enabled);
    Q_INVOKABLE void check();
    Q_INVOKABLE void install();
    // Cierra Bandyt y lo vuelve a abrir con la versión nueva.
    Q_INVOKABLE void restart();

signals:
    void changed();
    void updated();
    void versionFound(const QString &version);
    void versionInstalled(const QString &version);
    void installFailed(const QString &reason);

private:
    enum Task { Search, Engine, Install };
    void run(Task task);
    void finished(int code);
    qint64 lastCheck() const;
    QString m_base, m_error;
    QProcess m_process;
    QTimer m_timer;
    Task m_task = Search;
    QString m_new, m_appError;
    bool m_ready = false, m_installed = false;
};
