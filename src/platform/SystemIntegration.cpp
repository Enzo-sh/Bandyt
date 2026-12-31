#include "SystemIntegration.h"
#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMimeData>
#include <QProcess>
#include <QTimer>
#ifdef __GLIBC__
#include <malloc.h>
#endif
#include <QStandardPaths>

void SystemIntegration::copy(const QString &text) { QGuiApplication::clipboard()->setText(text); }

void SystemIntegration::copyBriefly(const QString &text)
{
    auto *mime = new QMimeData;
    mime->setText(text);
    mime->setData("x-kde-passwordManagerHint", "secret");
    mime->setData("ExcludeClipboardContentFromMonitorProcessing", "1");
    QGuiApplication::clipboard()->setMimeData(mime);
    QTimer::singleShot(30000, this, [text] {
        if (QGuiApplication::clipboard()->text() == text)
            QGuiApplication::clipboard()->clear();
    });
}

void SystemIntegration::trimMemory()
{
#ifdef __GLIBC__
    malloc_trim(0);
#endif
}

void SystemIntegration::trimSoon()
{
    if (m_trim.isActive())
        return;
    m_trim.setSingleShot(true);
    m_trim.callOnTimeout(this, &SystemIntegration::trimMemory, Qt::UniqueConnection);
    m_trim.start(3000);
}

bool SystemIntegration::openFile(const QString &path)
{
    return QFileInfo::exists(path) && QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

void SystemIntegration::showInFolder(const QString &path)
{
#ifdef Q_OS_WIN
    if (QFileInfo::exists(path)) {
        QProcess p;
        p.setProgram("explorer.exe");
        p.setNativeArguments("/select,\"" + QDir::toNativeSeparators(path) + "\"");
        p.startDetached();
        return;
    }
#else
    // Interfaz común de los administradores de archivos: abre la carpeta con el archivo marcado.
    if (QFileInfo::exists(path) && !QStandardPaths::findExecutable("dbus-send").isEmpty()) {
        const QString uri = QString::fromUtf8(QUrl::fromLocalFile(path).toEncoded()).replace(',', "%2C");
        const int code = QProcess::execute("dbus-send", {"--session", "--print-reply", "--reply-timeout=1500",
            "--dest=org.freedesktop.FileManager1", "--type=method_call", "/org/freedesktop/FileManager1",
            "org.freedesktop.FileManager1.ShowItems", "array:string:" + uri, "string:"});
        if (code == 0)
            return;
    }
#endif
    QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
}

bool SystemIntegration::canSetDefault() const
{
#ifdef Q_OS_WIN
    return true;
#else
    return !QStandardPaths::findExecutable("xdg-settings").isEmpty()
        && !QStandardPaths::locate(QStandardPaths::ApplicationsLocation, "bandyt.desktop").isEmpty();
#endif
}

bool SystemIntegration::isDefaultBrowser() const
{
#ifdef Q_OS_WIN
    return false;
#else
    QProcess p;
    p.start("xdg-settings", {"get", "default-web-browser"});
    return p.waitForFinished(2000) && p.readAllStandardOutput().trimmed() == "bandyt.desktop";
#endif
}

bool SystemIntegration::makeDefaultBrowser()
{
#ifdef Q_OS_WIN
    return QDesktopServices::openUrl(QUrl("ms-settings:defaultapps")); // Windows exige que lo elija el usuario
#else
    return QProcess::execute("xdg-settings", {"set", "default-web-browser", "bandyt.desktop"}) == 0 && isDefaultBrowser();
#endif
}
