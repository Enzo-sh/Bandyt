#include "Graphics.h"
#include <QDir>
#include <QFile>
#include <QTimer>

static QString readLine(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()).trimmed() : QString();
}

static bool videoDriver(const QStringList &names)
{
    for (const char *dir : {"/usr/lib/x86_64-linux-gnu/dri", "/usr/lib64/dri", "/usr/lib/dri", "/usr/lib64/dri-nonfree"})
        for (const QString &n : names)
            if (QFile::exists(QString(dir) + '/' + n + "_drv_video.so"))
                return true;
    return false;
}

Graphics::Card Graphics::detect(const QString &sys, const QString &proc)
{
    Card best;
    const auto cards = QDir(sys).entryList({"card?", "card??"}, QDir::Dirs);
    for (const QString &c : cards) {
        const QString dev = sys + '/' + c + "/device/";
        const QString id = readLine(dev + "vendor");
        Card card;
        card.vramMb = int(readLine(dev + "mem_info_vram_total").toLongLong() / 1048576);
        if (id == "0x10de") {
            card.vendor = "NVIDIA";
            card.dedicated = true;
            for (const QString &g : QDir(proc).entryList(QDir::Dirs | QDir::NoDotAndDotDot))
                for (const QString &line : readLine(proc + '/' + g + "/information").split('\n'))
                    if (line.startsWith("Model:"))
                        card.name = line.mid(6).trimmed();
            card.videoDriver = videoDriver({"nvidia"});
        } else if (id == "0x1002") {
            card.vendor = "AMD";
            card.dedicated = card.vramMb >= 2048;
            card.videoDriver = videoDriver({"radeonsi", "r600"});
        } else if (id == "0x8086") {
            card.vendor = "Intel";
            card.videoDriver = videoDriver({"iHD", "i965"});
        } else {
            continue;
        }
        if (best.vendor.isEmpty() || (card.dedicated && !best.dedicated))
            best = card;
    }
    return best;
}

QString Graphics::choose(const QString &preference, const Card &card, int failedStarts)
{
    if (failedStarts > 0 || preference == "compatible")
        return "compatible";
    if (preference == "performance")
        return "performance";
    return card.dedicated ? "performance" : "balanced";
}

Graphics::Graphics(const QString &preference, bool acceleration, const QString &dataDir, QObject *parent)
    : QObject(parent), m_card(detect()), m_marker(dataDir + "/graficos.arranque")
{
    m_failed = readLine(m_marker).toInt();
    m_mode = acceleration ? choose(preference, m_card, m_failed) : QString("software");
    m_recovered = acceleration && m_failed > 0 && preference != "compatible";
}

QString Graphics::card() const
{
    if (m_card.vendor.isEmpty())
#ifdef Q_OS_WIN
        return "La elige Windows"; // por Direct3D; se ve en Diagnóstico
#else
        return "No se detectó una placa de video";
#endif
    QString s = m_card.name.isEmpty() ? m_card.vendor + (m_card.dedicated ? " dedicada" : " integrada") : m_card.name;
    if (m_card.vramMb >= 1024)
        s += QString(", %1 GB").arg(qRound(m_card.vramMb / 1024.0));
    return s;
}

QStringList Graphics::flags() const
{
    if (m_mode == "software")
        return {"--disable-gpu", "--disable-gpu-compositing"};
    if (m_mode == "compatible")
        return {};
    QStringList f{"--enable-gpu-rasterization"};
    if (m_mode == "performance") {
        // Dibuja las páginas en la placa y guarda más partes ya dibujadas en su
        // memoria: menos RAM y menos procesador al desplazarse.
        const int tiles = m_card.vramMb > 0 ? qBound(256, m_card.vramMb / 8, 1024) : 512;
        f << "--ignore-gpu-blocklist" << "--num-raster-threads=4" << QString("--force-gpu-mem-available-mb=%1").arg(tiles);
    }
    return f;
}

QStringList Graphics::features() const
{
    if ((m_mode != "performance" && m_mode != "balanced") || !m_card.videoDriver)
        return {};
    QStringList f{"AcceleratedVideoDecodeLinuxGL"};
    if (m_card.vendor == "NVIDIA")
        f << "VaapiOnNvidiaGPUs";
    return f;
}

void Graphics::watchStart()
{
    if (m_mode == "software")
        return;
    QFile f(m_marker);
    if (f.open(QIODevice::WriteOnly))
        f.write(QByteArray::number(m_mode == "compatible" ? m_failed : m_failed + 1));
    f.close();
    // Tras una caída se usa el modo compatible una vez; si va bien, después se reintenta.
    QTimer::singleShot(15000, this, &Graphics::cleanExit);
}

void Graphics::cleanExit() { QFile::remove(m_marker); }
