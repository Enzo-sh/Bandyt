#pragma once
#include <QObject>
#include <QStringList>

class QSettings;

// Detecta la placa de video y elige cómo usarla. Si el navegador se cae apenas
// arranca, la vez siguiente abre en modo compatible.
class Graphics : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString card READ card CONSTANT)
    Q_PROPERTY(QString mode READ mode CONSTANT)
    Q_PROPERTY(bool recovered READ recovered CONSTANT)
public:
    struct Card { QString vendor, name; int vramMb = 0; bool dedicated = false; bool videoDriver = false; };
    // preference: auto | performance | compatible
    Graphics(const QString &preference, bool acceleration, const QString &dataDir, QObject *parent = nullptr);

    QString card() const;
    QString mode() const { return m_mode; } // performance | balanced | compatible | software
    bool recovered() const { return m_recovered; }
    QStringList flags() const;
    QStringList features() const;
    // La ventana ya está en pantalla: se vigilan los primeros segundos.
    void watchStart();
    void cleanExit();

    static Card detect(const QString &sys = "/sys/class/drm", const QString &proc = "/proc/driver/nvidia/gpus");
    static QString choose(const QString &preference, const Card &card, int failedStarts);

private:
    Card m_card;
    QString m_mode, m_marker;
    int m_failed = 0;
    bool m_recovered = false;
};
