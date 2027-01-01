#pragma once
#include <QHash>
#include <QObject>
#include <QVariantList>

// Consumo real del navegador y de sus procesos hijos, leído del sistema operativo.
// Solo trabaja cuando se llama a refresh(); no tiene temporizadores propios.
class ProcessStats : public QObject
{
    Q_OBJECT
    Q_PROPERTY(double totalMb READ totalMb NOTIFY refreshed)
    Q_PROPERTY(double cpuPercent READ cpuPercent NOTIFY refreshed)
    Q_PROPERTY(QVariantList processes READ processes NOTIFY refreshed)
    Q_PROPERTY(double systemTotalMb READ systemTotalMb NOTIFY refreshed)
    Q_PROPERTY(double systemFreeMb READ systemFreeMb NOTIFY refreshed)
public:
    explicit ProcessStats(QObject *parent = nullptr) : QObject(parent) {}
    Q_INVOKABLE void refresh();
    Q_INVOKABLE double memoryOf(qint64 pid) const;
    // true cuando queda menos del 10 % de la RAM (o menos de 700 MB).
    Q_INVOKABLE bool underPressure();

    static qint64 ownCpuMs(); // tiempo de procesador de Bandyt y sus procesos

    double totalMb() const { return m_total; }
    double cpuPercent() const { return m_cpu; }
    QVariantList processes() const { return m_list; }
    double systemTotalMb() const { return m_sysTotal; }
    double systemFreeMb() const { return m_sysFree; }

signals:
    void refreshed();

private:
    struct Proc { qint64 pid, parent; double mb = 0; qint64 cpuMs = 0; QString kind; };
    static QList<Proc> collect();      // procesos propios
    void readSystemMemory();
    QList<Proc> m_procs;
    QHash<qint64, qint64> m_lastCpu;
    qint64 m_lastAt = 0;
    double m_total = 0, m_cpu = 0, m_sysTotal = 0, m_sysFree = 0;
    QVariantList m_list;
};
