#pragma once
#include <QElapsedTimer>
#include <QObject>
#include <QTimer>

// Qué lugar ocupa Bandyt mientras se usa otro programa. Mira el sistema solo cuando Bandyt
// no está adelante; con Bandyt en uso no hay temporizadores.
class Background : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool away READ away WRITE setAway NOTIFY awayChanged) // ninguna ventana de Bandyt tiene el foco
    Q_PROPERTY(int level READ level NOTIFY levelChanged)
    Q_PROPERTY(QString mode MEMBER m_mode NOTIFY modeChanged)        // auto | always | never
public:
    // InUse: todo normal. Behind: las pestañas que no se ven se congelan y baja la prioridad.
    // Yield: otro programa necesita el equipo; también se detiene lo que se ve y se libera memoria.
    enum Level { InUse, Behind, Yield };
    Q_ENUM(Level)
    struct Reading { double waiting = 0 /* % del tiempo con alguien esperando turno */, others = 0 /* núcleos que usan los demás */, freeMb = 0, totalMb = 0; bool game = false; };

    explicit Background(QObject *parent = nullptr);
    bool away() const { return m_away; }
    void setAway(bool away);
    int level() const { return m_level; }

    // Un grupo propio en el administrador del sistema: su prioridad baja y vuelve a subir.
    // Hay que llamarla antes de que el motor cree sus procesos.
    void claimOwnGroup();

    static Level decide(qint64 awayMs, int busyReadings, bool game, const QString &mode);
    static bool busy(const Reading &r);

signals:
    void awayChanged();
    void levelChanged();
    void modeChanged();

private:
    void look();
    void setLevel(Level l);
    Reading read();
    double othersCores();
    void setWeight(int weight);
    bool m_away = false;
    Level m_level = InUse;
    QString m_mode = "auto", m_unit;
    int m_busyReadings = 0;
    QElapsedTimer m_since;
    QTimer m_timer;
    qint64 m_busy = 0, m_own = 0;
    QElapsedTimer m_read;
};
