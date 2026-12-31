#include "IconProvider.h"
#include <QFile>
#include <QPainter>
#include <QSvgRenderer>

QImage IconProvider::requestImage(const QString &id, QSize *size, const QSize &requested)
{
    const QString name = id.section('/', 0, 0), color = id.section('/', 1, 1);
    QFile f(":/bandyt/icons/" + name + ".svg");
    if (!f.open(QIODevice::ReadOnly)) {
        qWarning("Icono inexistente: %s", qPrintable(name));
        return {};
    }
    QSvgRenderer svg(f.readAll().replace("currentColor", "#" + color.toLatin1()));
    QSize s = svg.defaultSize();
    if (requested.width() > 0)
        s = s.scaled(requested.width(), requested.height() > 0 ? requested.height() : 4096, Qt::KeepAspectRatio);
    QImage img(s, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    svg.render(&p);
    if (size)
        *size = s;
    return img;
}
