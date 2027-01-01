#include "ProcessStats.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QSet>
#include <algorithm>

#ifdef Q_OS_WIN
#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>
#else
#include <unistd.h>
#endif

static QString kindFromArgs(const QString &args)
{
    if (args.contains("--type=renderer")) return "Página";
    if (args.contains("--type=gpu-process")) return "Gráficos";
    if (args.contains("--type=utility")) return "Servicio";
    if (args.contains("--type=zygote")) return "Auxiliar";
    return "Navegador";
}

#ifdef Q_OS_WIN

QList<ProcessStats::Proc> ProcessStats::collect()
{
    QList<Proc> all, mine;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE)
        return mine;
    PROCESSENTRY32W e{};
    e.dwSize = sizeof e;
    for (BOOL ok = Process32FirstW(snap, &e); ok; ok = Process32NextW(snap, &e))
        all << Proc{qint64(e.th32ProcessID), qint64(e.th32ParentProcessID)};
    CloseHandle(snap);
    const qint64 self = QCoreApplication::applicationPid();
    for (Proc p : all) {
        if (p.pid != self && p.parent != self)
            continue;
        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, DWORD(p.pid));
        if (!h)
            continue;
        PROCESS_MEMORY_COUNTERS_EX mem{};
        if (GetProcessMemoryInfo(h, reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&mem), sizeof mem))
            p.mb = double(mem.PrivateUsage) / 1048576.0;
        FILETIME c, x, k, u;
        if (GetProcessTimes(h, &c, &x, &k, &u)) {
            const auto ms = [](const FILETIME &f) { return ((qint64(f.dwHighDateTime) << 32) | f.dwLowDateTime) / 10000; };
            p.cpuMs = ms(k) + ms(u);
        }
        CloseHandle(h);
        p.kind = p.pid == self ? "Navegador" : "Página o servicio";
        mine << p;
    }
    return mine;
}

void ProcessStats::readSystemMemory()
{
    MEMORYSTATUSEX m{};
    m.dwLength = sizeof m;
    if (GlobalMemoryStatusEx(&m)) {
        m_sysTotal = double(m.ullTotalPhys) / 1048576.0;
        m_sysFree = double(m.ullAvailPhys) / 1048576.0;
    }
}

#else

static QByteArray slurp(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

QList<ProcessStats::Proc> ProcessStats::collect()
{
    static const double pageMb = double(sysconf(_SC_PAGESIZE)) / 1048576.0;
    static const double tickMs = 1000.0 / double(sysconf(_SC_CLK_TCK));
    QHash<qint64, Proc> all;
    QMultiHash<qint64, qint64> children;
    const auto dirs = QDir("/proc").entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &d : dirs) {
        bool ok = false;
        const qint64 pid = d.toLongLong(&ok);
        if (!ok)
            continue;
        const QByteArray stat = slurp("/proc/" + d + "/stat");
        const auto f = stat.mid(stat.lastIndexOf(')') + 2).split(' ');
        if (f.size() < 13)
            continue;
        const Proc p{pid, f[1].toLongLong(), 0, qint64(double(f[11].toLongLong() + f[12].toLongLong()) * tickMs), {}};
        all.insert(pid, p);
        children.insert(p.parent, pid);
    }
    QList<Proc> mine;
    QList<qint64> pending{QCoreApplication::applicationPid()};
    while (!pending.isEmpty()) {
        const qint64 pid = pending.takeFirst();
        pending += children.values(pid);
        Proc p = all.value(pid);
        const QString base = "/proc/" + QString::number(pid);
        // Memoria privada: residente menos compartida. No cuenta dos veces las bibliotecas.
        const auto statm = slurp(base + "/statm").split(' ');
        if (statm.size() > 2)
            p.mb = double(statm[1].toLongLong() - statm[2].toLongLong()) * pageMb;
        p.kind = kindFromArgs(QString::fromUtf8(slurp(base + "/cmdline").replace('\0', ' ')));
        mine << p;
    }
    return mine;
}

void ProcessStats::readSystemMemory()
{
    for (const QByteArray &line : slurp("/proc/meminfo").split('\n')) {
        const double mb = line.simplified().split(' ').value(1).toDouble() / 1024.0;
        if (line.startsWith("MemTotal:")) m_sysTotal = mb;
        else if (line.startsWith("MemAvailable:")) m_sysFree = mb;
    }
}

#endif

qint64 ProcessStats::ownCpuMs()
{
    qint64 sum = 0;
    for (const Proc &p : collect())
        sum += p.cpuMs;
    return sum;
}

bool ProcessStats::underPressure()
{
    readSystemMemory();
    return m_sysTotal > 0 && m_sysFree < std::max(700.0, m_sysTotal * 0.10);
}

void ProcessStats::refresh()
{
    m_procs = collect();
    readSystemMemory();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    QHash<qint64, qint64> cpu;
    m_total = 0;
    qint64 spent = 0;
    m_list.clear();
    std::sort(m_procs.begin(), m_procs.end(), [](const Proc &a, const Proc &b) { return a.mb > b.mb; });
    const double elapsed = m_lastAt ? double(now - m_lastAt) : 0;
    for (const Proc &p : std::as_const(m_procs)) {
        m_total += p.mb;
        cpu.insert(p.pid, p.cpuMs);
        const qint64 delta = m_lastCpu.contains(p.pid) ? p.cpuMs - m_lastCpu.value(p.pid) : 0;
        spent += delta;
        m_list << QVariantMap{{"pid", p.pid}, {"kind", p.kind}, {"mb", p.mb},
                              {"cpu", elapsed > 0 ? 100.0 * double(delta) / elapsed : 0.0}};
    }
    m_cpu = elapsed > 0 ? 100.0 * double(spent) / elapsed : 0;
    m_lastCpu = cpu;
    m_lastAt = now;
    emit refreshed();
}

double ProcessStats::memoryOf(qint64 pid) const
{
    for (const Proc &p : m_procs)
        if (p.pid == pid)
            return p.mb;
    return 0;
}
