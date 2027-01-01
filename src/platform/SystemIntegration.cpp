#include <QFile>
#include "SystemIntegration.h"
#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMimeData>
#include <QProcess>
#include <QRegularExpression>
#include <QTemporaryFile>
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

static QString output(const QString &program, const QStringList &args)
{
    QProcess p;
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert("LC_ALL", "C");
    p.setProcessEnvironment(env);
    p.start(program, args);
    return p.waitForFinished(4000) && p.exitCode() == 0 ? QString::fromUtf8(p.readAllStandardOutput()) : QString();
}

QVariantList SystemIntegration::printers() const
{
    QVariantList out;
#ifdef Q_OS_LINUX
    const QString def = output("lpstat", {"-d"}).section(": ", 1).trimmed();
    for (const QString &name : output("lpstat", {"-e"}).split('\n', Qt::SkipEmptyParts)) {
        const QVariantMap row{{"value", name.trimmed()}, {"text", QString(name.trimmed()).replace('_', ' ')}};
        name.trimmed() == def ? out.prepend(row) : out.append(row);
    }
#endif
    return out;
}

bool SystemIntegration::validPages(const QString &pages)
{
    static const QRegularExpression range("^\\s*\\d{1,5}(-\\d{1,5})?(\\s*,\\s*\\d{1,5}(-\\d{1,5})?)*\\s*$");
    return pages.trimmed().isEmpty() || range.match(pages).hasMatch();
}

QString SystemIntegration::temporaryPdf()
{
    QTemporaryFile f(QDir::tempPath() + "/bandyt-impresion-XXXXXX.pdf"); // queda legible solo para el usuario
    f.setAutoRemove(false);
    return f.open() ? f.fileName() : QString();
}

bool SystemIntegration::print(const QString &path, const QVariantMap &o)
{
    const QString pages = QString(o["pages"].toString()).remove(' ');
    QStringList args{"-n", QString::number(std::clamp(o["copies"].toInt(), 1, 99)), "-t", "Bandyt"};
    if (!o["printer"].toString().isEmpty())
        args << "-d" << o["printer"].toString();
    if (!pages.isEmpty() && validPages(pages))
        args << "-P" << pages;
    args << "-o" << (o["duplex"].toBool() ? "sides=two-sided-long-edge" : "sides=one-sided");
    if (o["gray"].toBool())
        args << "-o" << "print-color-mode=monochrome";
    args << "--" << path;
    QProcess p;
    p.start("lp", args); // lp copia el archivo a la cola antes de volver
    const bool ok = p.waitForFinished(20000) && p.exitCode() == 0;
    QFile::remove(path);
    return ok;
}

QString SystemIntegration::protectedVideo()
{
#ifdef Q_OS_LINUX
    const QString home = QDir::homePath(), lib = "/_platform_specific/linux_x64/libwidevinecdm.so";
    if (QFile::exists("/opt/google/chrome/WidevineCdm" + lib) || !QDir(home + "/.config/google-chrome/WidevineCdm").entryList({"[0-9]*"}, QDir::Dirs).isEmpty())
        return "Google Chrome";
    QDirIterator it(home + "/.mozilla/firefox", {"libwidevinecdm.so"}, QDir::Files, QDirIterator::Subdirectories);
    if (it.hasNext())
        return "Firefox";
#endif
    return {};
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

bool SystemIntegration::removeExport(const QUrl &file)
{
    const QString path = file.toLocalFile();
    return path.endsWith(".csv", Qt::CaseInsensitive) && QFile::remove(path);
}
