#include "Backdrop.h"
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImageReader>
#include <QPainter>
#include <QPainterPath>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QThreadPool>
#include <QUrl>

QString Wallpaper::s_cache;
static constexpr QSize kSmall(96, 54);

static QByteArray read(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.read(512 * 1024) : QByteArray();
}

static QString firstImage(const QString &path)
{
    const QFileInfo info(path);
    if (info.isFile())
        return path;
    if (info.isDir()) {
        QDirIterator it(path, {"*.jpg", "*.jpeg", "*.png", "*.webp"}, QDir::Files);
        if (it.hasNext())
            return it.next();
    }
    return {};
}

Wallpaper *Wallpaper::instance()
{
    static auto *w = new Wallpaper; // vive lo que vive el programa
    return w;
}

Wallpaper::Wallpaper()
{
    // Si cambió el fondo, se nota al volver a Bandyt.
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState s) {
        if (s == Qt::ApplicationActive)
            refresh();
    });
    refresh();
}

QString Wallpaper::cosmicPath(const QByteArray &config)
{
    static const QRegularExpression path("Path\\(\"((?:[^\"\\\\]|\\\\.)*)\"\\)");
    QString p = path.match(QString::fromUtf8(config)).captured(1);
    return p.replace("\\\"", "\"").replace("\\\\", "\\");
}

QString Wallpaper::find()
{
    if (const QString p = qEnvironmentVariable("BANDYT_FONDO"); !p.isEmpty())
        return firstImage(p);
    const QString home = QDir::homePath(), desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP").toUpper();
#ifdef Q_OS_WIN
    return firstImage(qEnvironmentVariable("APPDATA") + "/Microsoft/Windows/Themes/TranscodedWallpaper");
#endif
    if (desktop.contains("COSMIC")) {
        const QString conf = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
        const QString name = "/cosmic/com.system76.CosmicBackground/v1/";
        // El estado dice qué imagen se ve ahora, incluso si es una presentación.
        QStringList files{home + "/.local/state" + name + "wallpapers", conf + name + "all"};
        for (const QString &f : QDir(conf + name).entryList({"output.*"}, QDir::Files))
            files << conf + name + f;
        files << "/usr/share" + name + "all";
        for (const QString &f : files)
            if (const QString p = firstImage(cosmicPath(read(f))); !p.isEmpty())
                return p;
        return {};
    }
    if (desktop.contains("KDE")) {
        static const QRegularExpression image("^Image=(.+)$", QRegularExpression::MultilineOption);
        const auto m = image.match(QString::fromUtf8(read(home + "/.config/plasma-org.kde.plasma.desktop-appletsrc")));
        const QString p = m.captured(1).trimmed();
        return firstImage(p.startsWith("file:") ? QUrl(p).toLocalFile() : p);
    }
    if (desktop.contains("GNOME") || desktop.contains("UNITY") || desktop.contains("CINNAMON")) {
        const auto ask = [](const QString &key) {
            QProcess p;
            p.start("gsettings", {"get", key.startsWith("color") ? "org.gnome.desktop.interface" : "org.gnome.desktop.background", key});
            if (!p.waitForFinished(2000))
                return QString();
            return QString::fromUtf8(p.readAllStandardOutput()).trimmed().remove('\'');
        };
        QString p = ask("color-scheme").contains("dark") ? ask("picture-uri-dark") : QString();
        if (p.isEmpty())
            p = ask("picture-uri");
        return firstImage(p.startsWith("file:") ? QUrl(p).toLocalFile() : p);
    }
    return {};
}

QImage Wallpaper::soften(const QImage &source, bool dark)
{
    QImage a = source.scaled(kSmall, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation).convertToFormat(QImage::Format_RGB32);
    a = a.copy((a.width() - kSmall.width()) / 2, 0, kSmall.width(), kSmall.height());
    QImage b(a.size(), a.format());
    const int w = a.width(), h = a.height(), r = 4;
    // Tres pasadas de promedio en cada eje se ven como un desenfoque gaussiano.
    for (int pass = 0; pass < 6; ++pass) {
        const bool across = pass % 2;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                int sum[3] = {};
                for (int k = -r; k <= r; ++k) {
                    const QRgb c = across ? a.pixel(std::clamp(x + k, 0, w - 1), y) : a.pixel(x, std::clamp(y + k, 0, h - 1));
                    sum[0] += qRed(c); sum[1] += qGreen(c); sum[2] += qBlue(c);
                }
                const int n = 2 * r + 1;
                b.setPixel(x, y, qRgb(sum[0] / n, sum[1] / n, sum[2] / n));
            }
        a.swap(b);
    }
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            float hue, sat, light;
            QColor c(a.pixel(x, y));
            c.getHslF(&hue, &sat, &light);
            // Algo más de color, porque el tinte después lo apaga.
            c = QColor::fromHslF(std::max(0.f, hue), std::min(1.f, sat * 1.35f), light);
            // El texto va encima: ni muy claro en el tema oscuro ni muy oscuro en el claro.
            const float bright = 0.2126f * c.redF() + 0.7152f * c.greenF() + 0.0722f * c.blueF();
            const auto fit = [&](float v) {
                return dark ? v * std::min(1.f, 0.46f / std::max(0.01f, bright)) : v + (1 - v) * std::max(0.f, (0.72f - bright) / (1 - std::min(bright, 0.71f)));
            };
            a.setPixel(x, y, QColor::fromRgbF(fit(c.redF()), fit(c.greenF()), fit(c.blueF())).rgb());
        }
    return a;
}

void Wallpaper::refresh()
{
    if (m_loading || (m_last.isValid() && m_last.elapsed() < 30000))
        return;
    m_last.start();
    m_loading = true;
    QThreadPool::globalInstance()->start([this, key = m_key] {
        const QString path = find();
        const QString now = path.isEmpty() ? "-" : path + QString::number(QFileInfo(path).lastModified().toMSecsSinceEpoch());
        QImage dark, light;
        if (now != key) {
            const QString base = s_cache + "/fondo-" + QCryptographicHash::hash(now.toUtf8(), QCryptographicHash::Sha1).toHex().left(16);
            if (path.isEmpty() || !dark.load(base + "-o.png") || !light.load(base + "-c.png")) {
                QImageReader reader(path);
                reader.setAllocationLimit(512);
                reader.setAutoTransform(true);
                // Pedirla chica evita descomprimir la imagen entera en los formatos que lo permiten.
                if (const QSize s = reader.size(); s.isValid())
                    reader.setScaledSize(s.scaled(kSmall * 2, Qt::KeepAspectRatioByExpanding));
                QImage image = path.isEmpty() ? QImage() : reader.read();
                if (image.isNull()) { // sin fondo conocido: los colores de Bandyt
                    image = QImage(kSmall, QImage::Format_RGB32);
                    QPainter p(&image);
                    QLinearGradient g(0, 0, kSmall.width(), kSmall.height() / 2.0);
                    g.setColorAt(0, "#1B3A8C"); g.setColorAt(0.5, "#2E7BFF"); g.setColorAt(1, "#5B35B5");
                    p.fillRect(image.rect(), g);
                }
                dark = soften(image, true);
                light = soften(image, false);
                if (!path.isEmpty() && !s_cache.isEmpty()) {
                    for (const QString &old : QDir(s_cache).entryList({"fondo-*.png"}, QDir::Files))
                        QFile::remove(s_cache + "/" + old);
                    dark.save(base + "-o.png");
                    light.save(base + "-c.png");
                }
            }
        }
        QMetaObject::invokeMethod(this, [this, now, dark, light] {
            m_loading = false;
            if (now == m_key)
                return;
            m_key = now;
            m_dark = dark;
            m_light = light;
            emit changed();
        });
    });
}

Backdrop::Backdrop(QQuickItem *parent) : QQuickPaintedItem(parent) { setAntialiasing(true); }

void Backdrop::setTranslucent(bool on)
{
    if (on == m_translucent)
        return;
    m_translucent = on;
    if (on)
        connect(Wallpaper::instance(), &Wallpaper::changed, this, [this] { update(); });
    else
        Wallpaper::instance()->disconnect(this);
    update();
}

void Backdrop::paint(QPainter *p)
{
    // Redondeo solo arriba: el camino sigue por debajo del borde inferior.
    QPainterPath shape;
    shape.addRoundedRect(QRectF(0, 0, width(), height() + m_radius), m_radius, m_radius);
    p->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    p->setPen(Qt::NoPen);
    p->fillPath(shape, m_tint);
    const QImage &image = m_translucent ? Wallpaper::instance()->image(m_isDark) : QImage();
    if (image.isNull())
        return;
    // La mitad de arriba del fondo, comprimida a la altura de la barra.
    QImage strip(boundingRect().size().toSize(), QImage::Format_RGB32);
    if (strip.isNull())
        return;
    {
        QPainter s(&strip);
        s.setRenderHint(QPainter::SmoothPixmapTransform);
        s.drawImage(QRectF(strip.rect()), image, QRectF(2, 2, image.width() - 4, 26));
        QColor veil = m_tint;
        veil.setAlphaF(m_isDark ? 0.4f : 0.45f);
        s.fillRect(strip.rect(), veil);
        // Un brillo suave arriba, como el canto de un vidrio.
        QLinearGradient shine(0, 0, 0, strip.height());
        shine.setColorAt(0, QColor(255, 255, 255, m_isDark ? 20 : 90));
        shine.setColorAt(1, QColor(255, 255, 255, 0));
        s.fillRect(strip.rect(), shine);
    }
    p->fillPath(shape, QBrush(strip));
}
