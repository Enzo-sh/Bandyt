#include "Updater.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QStandardPaths>

static constexpr qint64 kDay = 24 * 3600;

Updater::Updater(QObject *parent) : QObject(parent)
{
#ifdef Q_OS_LINUX
    // .../bandyt-app/motores/<versión>/bin/bandyt
    const QString base = QDir(QCoreApplication::applicationDirPath() + "/../../..").canonicalPath();
    if (QFile::exists(base + "/motor.py") && QFile::exists(base + "/motor.json"))
        m_base = base;
#endif
#ifdef Q_OS_UNIX
    m_process.setUnixProcessParameters(QProcess::UnixProcessFlag::CloseFileDescriptors);
#endif
    connect(&m_timer, &QTimer::timeout, this, [this] {
        m_timer.start(6 * 3600 * 1000);
        if (QDateTime::currentSecsSinceEpoch() - lastCheck() > kDay)
            check();
    });
    connect(&m_process, &QProcess::stateChanged, this, &Updater::changed);
    connect(&m_process, &QProcess::finished, this, [this](int code) {
        const QString out = QString::fromUtf8(m_process.readAllStandardOutput());
        m_error = code == 0 ? QString() : QString::fromUtf8(m_process.readAllStandardError()).trimmed().right(300);
        if (code == 0 && out.contains("actualizado")) {
            m_ready = true;
            emit updated();
        }
        emit changed();
    });
}

Updater::~Updater()
{
    // Interrumpirlo es seguro: el motor en uso no se toca hasta el último paso.
    if (busy()) {
        m_process.terminate();
        m_process.waitForFinished(3000);
    }
}

qint64 Updater::lastCheck() const
{
    QFile f(m_base + "/motor.json");
    return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll())["revisado"].toInteger() : 0;
}

void Updater::schedule(bool enabled)
{
    if (enabled && supported())
        m_timer.start(3 * 60 * 1000);
    else
        m_timer.stop();
}

void Updater::check()
{
    if (!supported() || busy() || m_ready)
        return;
    QStringList args{"-n", "19", "python3", m_base + "/motor.py", "actualizar"};
    // El motor no debe heredar las variables con que corre este proceso.
    auto env = QProcessEnvironment::systemEnvironment();
    env.remove("QTWEBENGINE_CHROMIUM_FLAGS");
    m_process.setProcessEnvironment(env);
    m_process.start("nice", args);
}

QString Updater::status() const
{
    if (!supported())
        return "En esta instalación no hay actualizaciones automáticas";
    if (busy())
        return "Buscando actualizaciones…";
    if (m_ready)
        return "Hay un motor nuevo listo. Se usa al reabrir Bandyt";
    if (!m_error.isEmpty())
        return "La última revisión falló: " + m_error;
    const qint64 at = lastCheck();
    return at ? "Al día. Última revisión: " + QLocale(QLocale::Spanish).toString(QDateTime::fromSecsSinceEpoch(at), "d 'de' MMMM, HH:mm")
              : QString("Todavía no se revisó");
}
