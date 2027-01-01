#include "SessionStore.h"
#include "TabModel.h"
#include <QFile>
#include <QJsonDocument>
#include <QSaveFile>

SessionStore::SessionStore(const QString &path, QObject *parent) : QObject(parent), m_path(path)
{
    QFile f(path);
    if (f.open(QIODevice::ReadOnly))
        m_saved = QJsonDocument::fromJson(f.readAll()).object()["windows"].toArray();
    m_timer.setSingleShot(true);
    m_timer.setInterval(1500);
    connect(&m_timer, &QTimer::timeout, this, &SessionStore::save);
}

int SessionStore::restore(int window, TabModel *tabs)
{
    return window < m_saved.size() ? tabs->restore(m_saved[window].toObject()) : 0;
}

void SessionStore::track(TabModel *tabs)
{
    m_finished = false;
    m_windows << tabs;
    connect(tabs, &TabModel::sessionDirty, this, [this] { if (!m_finished) m_timer.start(); });
    connect(tabs, &QObject::destroyed, this, [this, tabs] { m_windows.removeOne(tabs); });
    m_timer.start();
}

void SessionStore::untrack(TabModel *tabs)
{
    if (!m_windows.contains(tabs))
        return;
    if (m_windows.size() == 1)
        finish();
    disconnect(tabs, nullptr, this, nullptr);
    m_windows.removeOne(tabs);
    if (!m_finished)
        m_timer.start();
}

void SessionStore::finish()
{
    if (m_finished)
        return;
    save();
    m_finished = true;
    m_timer.stop();
}

void SessionStore::save()
{
    if (m_finished)
        return;
    QJsonArray windows;
    for (const TabModel *t : std::as_const(m_windows)) {
        const QJsonObject o = t->toJson();
        if (!o["tabs"].toArray().isEmpty())
            windows << o;
    }
    QSaveFile f(m_path);
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(QJsonObject{{"version", 1}, {"windows", windows}}).toJson(QJsonDocument::Compact));
        f.commit();
    }
}

QJsonArray SessionStore::openTabs() const
{
    QJsonArray out;
    for (const TabModel *w : std::as_const(m_windows))
        for (const Tab &t : w->tabs())
            if (t.url.scheme() == "http" || t.url.scheme() == "https")
                out << QJsonObject{{"u", t.url.toString()}, {"t", t.title}};
    return out;
}
