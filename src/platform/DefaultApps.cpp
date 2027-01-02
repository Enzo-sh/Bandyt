#include "DefaultApps.h"
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>

namespace DefaultApps
{
static constexpr auto kEntry = "bandyt.desktop";

QStringList groups() { return {"web", "pdf", "images", "media", "mail"}; }

QStringList types(const QString &g)
{
    if (g == "web") return {"x-scheme-handler/http", "x-scheme-handler/https", "text/html", "application/xhtml+xml"};
    if (g == "pdf") return {"application/pdf"};
    if (g == "images") return {"image/png", "image/jpeg", "image/gif", "image/webp", "image/avif", "image/svg+xml"};
    if (g == "media") return {"video/webm", "video/ogg", "audio/webm", "audio/ogg", "audio/flac"};
    if (g == "mail") return {"x-scheme-handler/mailto"};
    return {};
}

QStringList allTypes()
{
    QStringList out;
    for (const QString &g : groups())
        out << types(g);
    return out << "text/xml" << "application/xml" << "application/json" << "application/rss+xml" << "multipart/related" << "application/x-mimearchive";
}

static QString header(const QString &line)
{
    const QString t = line.trimmed();
    return t.startsWith('[') && t.endsWith(']') ? t.mid(1, t.size() - 2) : QString();
}

QString assigned(const QString &list, const QStringList &types, const QString &app)
{
    QStringList lines = list.split('\n');
    while (!lines.isEmpty() && lines.last().trimmed().isEmpty())
        lines.removeLast();
    const auto put = [&](const QString &section, bool keepOthers) {
        int from = -1, to = int(lines.size());
        for (int i = 0; i < lines.size(); ++i) {
            const QString h = header(lines[i]);
            if (h.isEmpty())
                continue;
            if (from >= 0) { to = i; break; }
            if (h == section)
                from = i;
        }
        if (from < 0) {
            if (!lines.isEmpty())
                lines << QString();
            lines << '[' + section + ']';
            from = int(lines.size()) - 1;
            to = int(lines.size());
        }
        while (to > from + 1 && lines[to - 1].trimmed().isEmpty())
            --to;
        for (const QString &type : types) {
            int at = -1;
            for (int i = from + 1; i < to && at < 0; ++i)
                if (lines[i].section('=', 0, 0).trimmed() == type)
                    at = i;
            QStringList apps{app};
            if (at >= 0 && keepOthers)
                for (const QString &other : lines[at].section('=', 1).split(';', Qt::SkipEmptyParts))
                    if (other.trimmed() != app)
                        apps << other.trimmed();
            const QString line = type + '=' + apps.join(';') + (keepOthers ? ";" : "");
            if (at >= 0)
                lines[at] = line;
            else
                lines.insert(to++, line);
        }
    };
    put("Default Applications", false);
    put("Added Associations", true);
    // Si alguna vez se la quitó de la lista, vuelve.
    bool removed = false;
    for (QString &line : lines) {
        if (const QString h = header(line); !h.isEmpty())
            removed = h == "Removed Associations";
        else if (removed && types.contains(line.section('=', 0, 0).trimmed())) {
            QStringList apps = line.section('=', 1).split(';', Qt::SkipEmptyParts);
            apps.removeAll(app);
            line = line.section('=', 0, 0) + '=' + apps.join(';') + (apps.isEmpty() ? "" : ";");
        }
    }
    return lines.join('\n') + '\n';
}

QString assignee(const QString &list, const QString &type)
{
    bool inside = false;
    for (const QString &line : list.split('\n')) {
        if (const QString h = header(line); !h.isEmpty())
            inside = h == "Default Applications";
        else if (inside && line.section('=', 0, 0).trimmed() == type)
            return line.section('=', 1).split(';', Qt::SkipEmptyParts).value(0).trimmed();
    }
    return {};
}

QString refreshedEntry(const QString &entry)
{
    QStringList lines = entry.split('\n');
    const QString wanted = "MimeType=" + allTypes().join(';') + ';';
    for (int i = 0, main = 0; i < lines.size(); ++i) {
        if (const QString h = header(lines[i]); !h.isEmpty())
            main = h == "Desktop Entry";
        else if (main && lines[i].startsWith("MimeType=")) {
            lines[i] = wanted;
            return lines.join('\n');
        }
    }
    return entry;
}

#ifdef Q_OS_WIN
bool isDefault(const QString &g)
{
    static const QHash<QString, QString> kKeys{
        {"web", "Shell\\Associations\\UrlAssociations\\https"}, {"mail", "Shell\\Associations\\UrlAssociations\\mailto"},
        {"pdf", "CurrentVersion\\Explorer\\FileExts\\.pdf"}, {"images", "CurrentVersion\\Explorer\\FileExts\\.png"},
        {"media", "CurrentVersion\\Explorer\\FileExts\\.webm"}};
    const QSettings choice("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\" + kKeys.value(g) + "\\UserChoice", QSettings::NativeFormat);
    return choice.value("ProgId").toString().startsWith("Bandyt");
}
bool makeDefault(const QString &) { return false; }
void refreshMenuEntry() {}
#else
static QString read(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

static bool write(const QString &path, const QString &text)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    // Hay quien tiene este archivo enlazado a una carpeta de configuraciones: se escribe donde está de verdad.
    const QString real = QFileInfo(path).isSymLink() ? QFileInfo(path).canonicalFilePath() : path;
    QSaveFile f(real.isEmpty() ? path : real);
    return f.open(QIODevice::WriteOnly) && f.write(text.toUtf8()) >= 0 && f.commit();
}

// Los archivos en orden de precedencia: los del escritorio en uso van antes que el general.
static QStringList lists(const QString &dir)
{
    QStringList out;
    for (const QString &d : qEnvironmentVariable("XDG_CURRENT_DESKTOP").split(':', Qt::SkipEmptyParts))
        out << dir + '/' + d.toLower() + "-mimeapps.list";
    return out << dir + "/mimeapps.list";
}

bool isDefault(const QString &g)
{
    QStringList files;
    for (const QString &d : QStandardPaths::standardLocations(QStandardPaths::GenericConfigLocation))
        files << lists(d);
    for (const QString &d : QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation))
        files << lists(d);
    QStringList texts;
    for (const QString &f : std::as_const(files))
        if (const QString t = read(f); !t.isEmpty())
            texts << t;
    const QStringList wanted = types(g);
    return !wanted.isEmpty() && std::all_of(wanted.begin(), wanted.end(), [&](const QString &type) {
        for (const QString &t : std::as_const(texts))
            if (const QString app = assignee(t, type); !app.isEmpty())
                return app == kEntry;
        return false;
    });
}

bool makeDefault(const QString &g)
{
    const QStringList wanted = types(g);
    if (wanted.isEmpty())
        return false;
    refreshMenuEntry(); // el sistema solo acepta un tipo que el programa declara
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    for (const QString &f : lists(dir))
        if (f.endsWith("/mimeapps.list") || QFile::exists(f))
            if (!write(f, assigned(read(f), wanted, kEntry)))
                return false;
    // Algunos escritorios guardan aparte cuál es el navegador.
    if (g == "web" && !QStandardPaths::findExecutable("xdg-settings").isEmpty()) {
        QProcess p;
        p.start("xdg-settings", {"set", "default-web-browser", kEntry});
        p.waitForFinished(5000);
    }
    return isDefault(g);
}

void refreshMenuEntry()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation), own = dir + '/' + kEntry;
    QString text = read(own);
    if (text.isEmpty()) {
        // Instalado con el .deb: ese acceso no es nuestro. Si quedó viejo, se usa una copia, que
        // desaparece del menú si se desinstala el paquete.
        text = read(QStandardPaths::locate(QStandardPaths::ApplicationsLocation, kEntry));
        if (text.isEmpty() || refreshedEntry(text) == text)
            return;
        text.replace("\nExec=/usr/bin/bandyt %U", "\nTryExec=/usr/bin/bandyt\nExec=/usr/bin/bandyt %U");
    } else if (refreshedEntry(text) == text)
        return;
    if (write(own, refreshedEntry(text)) && !QStandardPaths::findExecutable("update-desktop-database").isEmpty()) {
        QProcess p;
        p.start("update-desktop-database", {dir});
        p.waitForFinished(5000);
    }
}
#endif
}
