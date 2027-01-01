#pragma once
#include <QDateTime>
#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>
#include "AdFilter.h"

// Listas del bloqueador: las baja, las guarda y las compila fuera del hilo de la interfaz.
// RequestFilter consulta el resultado en cada pedido.
class AdBlocker : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
public:
    AdBlocker(const QString &dataDir, const QString &builtin, QObject *parent = nullptr);
    void setEnabled(bool enabled);
    void setHiding(bool on) { m_hiding = on; }
    void setLists(const QStringList &names);
    void setOwnRules(const QString &rules);
    void setExceptions(const QStringList &hosts);

    std::shared_ptr<const AdFilter> filter() const { return m_enabled ? m_filter : nullptr; }
    bool excepted(const QString &host) const;
    // Excepciones de las propias listas para una página; se recuerda la última consultada.
    const AdFilter::Page &page(const QByteArray &url, const QByteArray &host) const;
    int count() const { return m_filter ? m_filter->count() : 0; }
    QString status() const;

    Q_INVOKABLE void update();
    // Lo que hay que ocultar en una página: names son las clases e ids que usa ("" = solo lo del sitio).
    Q_INVOKABLE QStringList hide(const QString &address, const QStringList &names, bool first) const;
    // De las direcciones de marcos e imágenes de una página, las que se bloquearon.
    Q_INVOKABLE QStringList holes(const QString &address, const QStringList &frames) const;
    static QByteArray hostOf(const QByteArray &url);

signals:
    void changed();

private:
    void schedule();
    void fetch();
    void compile();
    QString cached(const QString &list) const { return m_dir + '/' + list + ".txt"; }
    QString m_dir;
    QByteArray m_builtin, m_own, m_incoming;
    QStringList m_lists, m_exceptions;
    QList<std::pair<QString, QUrl>> m_queue; // lista a la que pertenece cada parte
    std::shared_ptr<const AdFilter> m_filter;
    mutable QByteArray m_pageUrl;
    mutable AdFilter::Page m_page;
    QDateTime m_updated;
    QNetworkAccessManager m_net;
    QTimer m_timer, m_soon;
    int m_round = 0;
    bool m_enabled = false, m_hiding = true, m_busy = false, m_failed = false;
};
