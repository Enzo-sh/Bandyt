#include "Updater.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QRegularExpression>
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
#ifdef Q_OS_WIN
    // El instalador deja al lado del programa un Python propio y el actualizador.
    const QString here = QCoreApplication::applicationDirPath();
    if (QFile::exists(here + "/actualizador/windows.py") && QFile::exists(here + "/python/python.exe"))
        m_base = here;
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
    connect(&m_process, &QProcess::finished, this, &Updater::finished);
}

void Updater::finished(int code)
{
    const QString out = QString::fromUtf8(m_process.readAllStandardOutput()).trimmed();
    const QString error = code == 0 ? QString() : QString::fromUtf8(m_process.readAllStandardError()).trimmed().right(300);
    const QString last = out.section('\n', -1);
    switch (m_task) {
    case Search:
        m_appError = error;
        if (last.startsWith("nueva ")) {
            const QString found = last.mid(6);
            if (found != m_new) {
                m_new = found;
                emit versionFound(found);
            }
        }
        // Una cosa por vez: primero se mira si hay un Bandyt nuevo y después el motor.
#ifndef Q_OS_WIN // ahí el motor viene con cada versión de Bandyt
        if (!m_ready)
            run(Engine);
#endif
        break;
    case Engine:
        m_error = error;
        if (code == 0 && out.contains("actualizado")) {
            m_ready = true;
            emit updated();
        }
        break;
    case Install:
        m_appError = error;
        if (last.startsWith("instalada ")) {
            m_installed = true;
            emit versionInstalled(last.mid(10));
        } else
            emit installFailed(error.isEmpty() ? QString("Ya no hay una versión nueva.") : error);
        break;
    }
    emit changed();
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
#ifdef Q_OS_WIN
    QFile f(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/bandyt/actualizacion.json");
#else
    QFile f(m_base + "/motor.json");
#endif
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
    if (supported() && !busy() && !m_ready && !m_installed)
        run(Search);
}

void Updater::install()
{
    if (supported() && !busy() && !m_new.isEmpty() && !m_installed)
        run(Install);
}

void Updater::run(Task task)
{
    m_task = task;
    static const char *const kActions[] = {"buscar", "actualizar", "programa"};
    // El motor no debe heredar las variables con que corre este proceso.
    auto env = QProcessEnvironment::systemEnvironment();
    env.remove("QTWEBENGINE_CHROMIUM_FLAGS");
    env.remove("QTWEBENGINE_REMOTE_DEBUGGING");
    m_process.setProcessEnvironment(env);
#ifdef Q_OS_WIN
    m_process.start(m_base + "/python/python.exe", {m_base + "/actualizador/windows.py", kActions[task], QCoreApplication::applicationVersion()});
#else
    // Lo que pidió el usuario va con prioridad normal; lo demás no debe notarse.
    QStringList args{"-n", task == Install ? "5" : "19", "python3", m_base + "/motor.py", kActions[task]};
    if (task != Engine)
        args << QCoreApplication::applicationVersion();
    m_process.start("nice", args);
#endif
}

void Updater::restart()
{
    if (!supported())
        return;
#ifdef Q_OS_WIN
    // El instalador ya está descargado y comprobado; espera a que Bandyt cierre y lo vuelve a abrir.
    QProcess::startDetached(m_base + "/python/pythonw.exe", {m_base + "/actualizador/windows.py", "reemplazar", QString::number(QCoreApplication::applicationPid())});
    QCoreApplication::quit();
#else
    // Espera a que este proceso termine: solo puede haber un Bandyt por perfil.
    QStringList args{"-c", "while kill -0 \"$1\" 2>/dev/null; do sleep 0.2; done; shift; exec \"$@\"", "bandyt",
                     QString::number(QCoreApplication::applicationPid()), m_base + "/bandyt"};
    args << QCoreApplication::arguments().mid(1).filter(QRegularExpression("^--data-dir")); // mismo perfil
    const auto all = QCoreApplication::arguments();
    if (const auto i = all.indexOf("--data-dir"); i > 0 && i + 1 < all.size())
        args << all[i + 1];
    QProcess::startDetached("sh", args);
    QCoreApplication::quit();
#endif
}

QString Updater::appStatus() const
{
    const QString mine = "Tenés la " + QCoreApplication::applicationVersion();
    if (!supported())
        return mine;
    if (m_installed)
        return "La " + m_new + " está lista. Se usa al reabrir Bandyt";
    if (installing())
        return "Instalando la " + m_new + "…";
    if (!m_new.isEmpty())
        return mine + ". Está disponible la " + m_new;
    if (!m_appError.isEmpty())
        return mine + ". No se pudo buscar: " + m_appError;
    return mine;
}

QString Updater::status() const
{
    if (!supported())
        return "En esta instalación no hay actualizaciones automáticas";
    if (busy() && m_task != Install)
        return "Buscando actualizaciones…";
    if (m_ready)
        return "Hay un motor nuevo listo. Se usa al reabrir Bandyt";
    if (!m_error.isEmpty())
        return "La última revisión falló: " + m_error;
    const qint64 at = lastCheck();
    return at ? "Al día. Última revisión: " + QLocale(QLocale::Spanish).toString(QDateTime::fromSecsSinceEpoch(at), "d 'de' MMMM, HH:mm")
              : QString("Todavía no se revisó");
}
