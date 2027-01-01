#include "Background.h"
#include "ProcessStats.h"
#include <QCoreApplication>
#include <QFile>
#include <algorithm>
#ifdef Q_OS_WIN
#include <windows.h>
#else
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusVariant>
#include <unistd.h>
#endif

// Tiempo que el procesador estuvo ocupado desde que arrancó el equipo, sumando los núcleos.
static qint64 systemBusyMs();

static constexpr int kFirstMs = 4000;   // cambiar un momento de ventana no cuenta
static constexpr int kEveryMs = 5000;
static constexpr int kYieldMs = 12000;

Background::Background(QObject *parent) : QObject(parent)
{
    connect(&m_timer, &QTimer::timeout, this, &Background::look);
    connect(this, &Background::modeChanged, this, [this] { if (m_mode == "never") setLevel(InUse); });
}

void Background::setAway(bool away)
{
    if (away == m_away)
        return;
    m_away = away;
    if (away) {
        m_since.start();
        m_busyReadings = 0;
        read(); // primera medida, para comparar
        m_timer.start(kFirstMs);
    } else {
        m_timer.stop();
        setLevel(InUse);
    }
    emit awayChanged();
}

Background::Level Background::decide(qint64 awayMs, int busyReadings, bool game, const QString &mode)
{
    if (mode == "never" || awayMs < kFirstMs - 200)
        return InUse;
    if (awayMs >= kYieldMs && (mode == "always" || game || busyReadings >= 2))
        return Yield;
    return Behind;
}

bool Background::busy(const Reading &r)
{
    return r.waiting >= 10 || r.others >= 1 || (r.totalMb > 0 && r.freeMb < std::max(900.0, r.totalMb * 0.12));
}

void Background::look()
{
    m_timer.setInterval(kEveryMs);
    const Reading r = read();
    m_busyReadings = busy(r) ? m_busyReadings + 1 : 0;
    const Level next = decide(m_since.elapsed(), m_busyReadings, r.game, m_mode);
    // Al ceder, la presión baja: solo se vuelve atrás cuando Bandyt vuelve a usarse.
    setLevel(std::max(next, m_mode == "never" ? InUse : m_level));
    if (m_level == Yield)
        m_timer.stop();
}

void Background::setLevel(Level l)
{
    if (l == m_level)
        return;
    setWeight(l == InUse ? 100 : l == Behind ? 30 : 10);
    m_level = l;
    emit levelChanged();
}

double Background::othersCores()
{
    const qint64 busy = systemBusyMs(), own = ProcessStats::ownCpuMs();
    double cores = 0;
    if (m_read.isValid() && m_read.elapsed() > 500) // si se cerró un proceso propio, su tiempo desaparece de la suma
        cores = double((busy - m_busy) - std::max<qint64>(0, own - m_own)) / double(m_read.elapsed());
    m_busy = busy;
    m_own = own;
    m_read.start();
    return std::max(0.0, cores);
}

#ifdef Q_OS_WIN
static qint64 systemBusyMs()
{
    FILETIME i, k, u;
    const auto n = [](const FILETIME &f) { return (qint64(f.dwHighDateTime) << 32) | f.dwLowDateTime; };
    return GetSystemTimes(&i, &k, &u) ? (n(k) + n(u) - n(i)) / 10000 : 0; // el tiempo del núcleo incluye el ocioso
}

Background::Reading Background::read()
{
    Reading r;
    r.others = othersCores();
    MEMORYSTATUSEX m{};
    m.dwLength = sizeof m;
    if (GlobalMemoryStatusEx(&m)) {
        r.totalMb = double(m.ullTotalPhys) / 1048576.0;
        r.freeMb = double(m.ullAvailPhys) / 1048576.0;
    }
    return r;
}
void Background::claimOwnGroup() {}
void Background::setWeight(int weight) { SetPriorityClass(GetCurrentProcess(), weight < 100 ? BELOW_NORMAL_PRIORITY_CLASS : NORMAL_PRIORITY_CLASS); }
#else
using Property = QPair<QString, QDBusVariant>;
struct Auxiliary { QString name; QList<Property> properties; };
Q_DECLARE_METATYPE(Auxiliary)
static QDBusArgument &operator<<(QDBusArgument &a, const Auxiliary &x) { a.beginStructure(); a << x.name << x.properties; a.endStructure(); return a; }
static const QDBusArgument &operator>>(const QDBusArgument &a, Auxiliary &x) { a.beginStructure(); a >> x.name >> x.properties; a.endStructure(); return a; }

static QByteArray slurp(const char *path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

static qint64 systemBusyMs()
{
    static const double tickMs = 1000.0 / double(sysconf(_SC_CLK_TCK));
    const auto f = slurp("/proc/stat").split('\n').value(0).simplified().split(' ');
    qint64 busy = 0;
    for (int i : {1, 2, 3, 6, 7}) // sin el tiempo ocioso ni el de espera de disco
        busy += f.value(i).toLongLong();
    return qint64(double(busy) * tickMs);
}

Background::Reading Background::read()
{
    Reading r;
    const QByteArray psi = slurp("/proc/pressure/cpu"); // no todos los sistemas la tienen
    if (const qsizetype at = psi.indexOf("avg10="); at > 0)
        r.waiting = psi.mid(at + 6, psi.indexOf(' ', at) - at - 6).toDouble();
    r.others = othersCores();
    for (const QByteArray &line : slurp("/proc/meminfo").split('\n')) {
        const double mb = line.simplified().split(' ').value(1).toDouble() / 1024.0;
        if (line.startsWith("MemTotal:")) r.totalMb = mb;
        else if (line.startsWith("MemAvailable:")) r.freeMb = mb;
    }
    // GameMode lo activan Steam, Lutris y muchos juegos. Si no está en marcha no se lo enciende.
    auto bus = QDBusConnection::sessionBus();
    const QString game = "com.feralinteractive.GameMode";
    if (bus.isConnected() && bus.interface()->isServiceRegistered(game)) {
        auto m = QDBusMessage::createMethodCall(game, "/com/feralinteractive/GameMode", "org.freedesktop.DBus.Properties", "Get");
        m << game << QString("ClientCount");
        r.game = bus.call(m, QDBus::Block, 200).arguments().value(0).value<QDBusVariant>().variant().toInt() > 0;
    }
    return r;
}

static QDBusMessage manager(const QString &method)
{
    return QDBusMessage::createMethodCall("org.freedesktop.systemd1", "/org/freedesktop/systemd1", "org.freedesktop.systemd1.Manager", method);
}

void Background::claimOwnGroup()
{
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected() || !bus.interface()->isServiceRegistered("org.freedesktop.systemd1"))
        return;
    qDBusRegisterMetaType<Property>();
    qDBusRegisterMetaType<QList<Property>>();
    qDBusRegisterMetaType<Auxiliary>();
    qDBusRegisterMetaType<QList<Auxiliary>>();
    const QString unit = QString("app-bandyt-%1.scope").arg(QCoreApplication::applicationPid());
    const QList<uint> self{uint(QCoreApplication::applicationPid())};
    const QList<Property> wanted{{"PIDs", QDBusVariant(QVariant::fromValue(self))}, {"Slice", QDBusVariant(QString("app.slice"))},
                                 {"Description", QDBusVariant(QString("Bandyt"))}, {"CPUWeight", QDBusVariant(qulonglong(100))},
                                 {"CollectMode", QDBusVariant(QString("inactive-or-failed"))}};
    auto m = manager("StartTransientUnit");
    m << unit << QString("fail") << QVariant::fromValue(wanted) << QVariant::fromValue(QList<Auxiliary>());
    if (bus.call(m, QDBus::Block, 800).type() == QDBusMessage::ReplyMessage)
        m_unit = unit;
}

void Background::setWeight(int weight)
{
    if (m_unit.isEmpty())
        return;
    auto m = manager("SetUnitProperties");
    m << m_unit << true << QVariant::fromValue(QList<Property>{{"CPUWeight", QDBusVariant(qulonglong(weight))}, {"IOWeight", QDBusVariant(qulonglong(weight))}});
    QDBusConnection::sessionBus().send(m);
}
#endif
