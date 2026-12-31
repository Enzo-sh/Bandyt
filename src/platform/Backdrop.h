#pragma once
#include <QElapsedTimer>
#include <QImage>
#include <QQuickPaintedItem>

// Fondo translúcido de la barra de pestañas: el fondo de pantalla del usuario,
// reducido y difuminado una sola vez. No es transparencia real, así que nunca se
// ve otra ventana detrás, y no le pide trabajo al compositor.
class Wallpaper : public QObject
{
    Q_OBJECT
public:
    static Wallpaper *instance();
    static void setCacheDir(const QString &dir) { s_cache = dir; }
    const QImage &image(bool dark) const { return dark ? m_dark : m_light; }
    void refresh();

    // Archivo de fondo que indica una configuración de COSMIC (formato RON).
    static QString cosmicPath(const QByteArray &config);
    // Copia chica, difuminada y con la claridad acotada para que el texto se lea.
    static QImage soften(const QImage &source, bool dark);

signals:
    void changed();

private:
    Wallpaper();
    static QString find();
    static QString s_cache;
    QImage m_dark, m_light;
    QString m_key;
    QElapsedTimer m_last;
    bool m_loading = false;
};

class Backdrop : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(QColor tint MEMBER m_tint WRITE setTint)
    Q_PROPERTY(bool dark MEMBER m_isDark WRITE setDark)
    Q_PROPERTY(bool translucent MEMBER m_translucent WRITE setTranslucent)
    Q_PROPERTY(qreal radius MEMBER m_radius WRITE setRadius)
public:
    explicit Backdrop(QQuickItem *parent = nullptr);
    void paint(QPainter *painter) override;
    void setTint(const QColor &c) { m_tint = c; update(); }
    void setDark(bool on) { m_isDark = on; update(); }
    void setTranslucent(bool on);
    void setRadius(qreal r) { m_radius = r; update(); }

private:
    QColor m_tint;
    qreal m_radius = 0;
    bool m_isDark = true, m_translucent = false;
};
