#pragma once
#include <QQuickImageProvider>

// image://icon/<nombre>/<rrggbb>: dibuja un SVG de assets/icons con el color pedido.
class IconProvider : public QQuickImageProvider
{
public:
    IconProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}
    QImage requestImage(const QString &id, QSize *size, const QSize &requested) override;
};
