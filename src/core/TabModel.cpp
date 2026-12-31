#include "TabModel.h"
#include "UrlTools.h"
#include <QElapsedTimer>
#include <QJsonArray>
#include <algorithm>

int TabModel::s_nextId = 1;
static constexpr int kMaxClosed = 25;

qint64 TabModel::clockMs()
{
    static QElapsedTimer t = [] { QElapsedTimer e; e.start(); return e; }();
    return t.elapsed();
}

int TabModel::indexOf(int id) const
{
    for (int i = 0; i < m_tabs.size(); ++i)
        if (m_tabs[i].id == id)
            return i;
    return -1;
}

Tab *TabModel::find(int id)
{
    const int i = indexOf(id);
    return i < 0 ? nullptr : &m_tabs[i];
}

int TabModel::pinnedCount() const
{
    return int(std::count_if(m_tabs.begin(), m_tabs.end(), [](const Tab &t) { return t.pinned; }));
}

void TabModel::notify(int row, QList<int> roles)
{
    if (row >= 0)
        emit dataChanged(index(row), index(row), roles);
}

int TabModel::add(const QUrl &url, const QVariantMap &o)
{
    Tab t;
    t.id = s_nextId++;
    t.url = url;
    t.title = o.value("title").toString();
    t.icon = o.value("icon").toString();
    t.pinned = o.value("pinned").toBool();
    t.zoom = o.value("zoom", 1.0).toDouble();
    t.openerId = o.value("openerId").toInt();
    t.lastActive = clockMs();

    int row = count();
    if (t.pinned) {
        row = pinnedCount();
    } else if (const int opener = indexOf(int(t.openerId)); opener >= 0) {
        // Junto a quien la abrió, después de sus otras hijas.
        row = opener + 1;
        while (row < count() && m_tabs[row].openerId == t.openerId)
            ++row;
        row = std::max(row, pinnedCount());
    }
    beginInsertRows({}, row, row);
    m_tabs.insert(row, t);
    endInsertRows();
    emit countChanged();
    if (!o.value("background").toBool() || !m_current)
        activate(t.id);
    else
        emit currentChanged(); // el índice actual pudo correrse
    emit sessionDirty();
    return t.id;
}

void TabModel::activate(int id)
{
    Tab *next = find(id);
    if (!next || id == m_current)
        return;
    const int previous = indexOf(m_current);
    const qint64 now = clockMs();
    if (previous >= 0)
        m_tabs[previous].lastActive = now;
    next->lastActive = now;
    m_current = id;
    notify(previous, {Current});
    notify(indexOf(id), {Current});
    emit currentChanged();
    emit sessionDirty();
}

void TabModel::activateIndex(int i)
{
    if (i >= 0 && i < count())
        activate(m_tabs[i].id);
}

void TabModel::step(int delta)
{
    if (count() > 1)
        activate(m_tabs[(currentIndex() + delta + count()) % count()].id);
}

static QJsonObject tabJson(const Tab &t)
{
    QJsonObject o{{"url", t.url.toString()}, {"title", t.title}};
    if (!t.icon.isEmpty()) o["icon"] = t.icon;
    if (t.pinned) o["pinned"] = true;
    if (t.zoom != 1.0) o["zoom"] = t.zoom;
    return o;
}

void TabModel::removeAt(int row)
{
    const Tab t = m_tabs[row];
    emit aboutToClose(t.id);
    if (!t.url.isEmpty() && t.url != QUrl("bandyt:inicio")) {
        QJsonObject o = tabJson(t);
        o["index"] = row;
        m_closed << o;
        if (m_closed.size() > kMaxClosed)
            m_closed.removeFirst();
        emit closedChanged();
    }
    if (t.id == m_current && count() > 1) {
        // Hija de otra pestaña: se vuelve a la madre. Si no, a la vecina.
        const int opener = indexOf(int(t.openerId));
        const int next = opener >= 0 ? opener : (row + 1 < count() ? row + 1 : row - 1);
        activate(m_tabs[next].id);
    }
    beginRemoveRows({}, row, row);
    m_tabs.removeAt(row);
    endRemoveRows();
    if (m_tabs.isEmpty())
        m_current = 0;
    emit countChanged();
    emit currentChanged();
}

void TabModel::close(int id)
{
    const int row = indexOf(id);
    if (row < 0)
        return;
    removeAt(row);
    if (m_tabs.isEmpty())
        emit emptied();
    else
        emit sessionDirty();
}

void TabModel::closeOthers(int id)
{
    if (indexOf(id) < 0)
        return;
    activate(id);
    for (int i = count() - 1; i >= 0; --i)
        if (m_tabs[i].id != id && !m_tabs[i].pinned)
            removeAt(i);
    emit sessionDirty();
}

void TabModel::closeToRight(int id)
{
    const int row = indexOf(id);
    if (row < 0)
        return;
    if (currentIndex() > row)
        activate(id);
    for (int i = count() - 1; i > row; --i)
        if (!m_tabs[i].pinned)
            removeAt(i);
    emit sessionDirty();
}

void TabModel::move(int from, int to)
{
    if (from < 0 || from >= count() || from == to)
        return;
    // Las fijadas quedan siempre adelante.
    const int pins = pinnedCount();
    to = m_tabs[from].pinned ? std::clamp(to, 0, pins - 1) : std::clamp(to, pins, count() - 1);
    if (from == to)
        return;
    beginMoveRows({}, from, from, {}, to > from ? to + 1 : to);
    m_tabs.move(from, to);
    endMoveRows();
    emit currentChanged();
    emit sessionDirty();
}

void TabModel::setPinned(int id, bool pinned)
{
    const int row = indexOf(id);
    if (row < 0 || m_tabs[row].pinned == pinned)
        return;
    const int target = pinned ? pinnedCount() : pinnedCount() - 1;
    m_tabs[row].pinned = pinned;
    notify(row, {Pinned});
    if (row != target) {
        beginMoveRows({}, row, row, {}, target > row ? target + 1 : target);
        m_tabs.move(row, target);
        endMoveRows();
    }
    emit countChanged();
    emit currentChanged();
    emit sessionDirty();
}

int TabModel::reopenClosed()
{
    if (m_closed.isEmpty())
        return 0;
    const QJsonObject o = m_closed.takeLast();
    emit closedChanged();
    const int id = add(QUrl(o["url"].toString()), o.toVariantMap());
    if (!o["pinned"].toBool())
        move(indexOf(id), std::min(o["index"].toInt(), count() - 1));
    return id;
}

int TabModel::duplicate(int id)
{
    const Tab *t = find(id);
    if (!t)
        return 0;
    return add(t->url, {{"title", t->title}, {"icon", t->icon}, {"zoom", t->zoom}, {"openerId", id}});
}

void TabModel::set(int id, const QString &role, const QVariant &v)
{
    Tab *t = find(id);
    if (!t)
        return;
    const auto apply = [&](auto &field, auto value, int r, bool dirty = false) {
        if (field == value)
            return;
        field = value;
        notify(indexOf(id), {r});
        if (dirty)
            emit sessionDirty();
    };
    if (role == "url") apply(t->url, v.toUrl(), Url, true);
    else if (role == "title") apply(t->title, v.toString(), Title, true);
    else if (role == "icon") apply(t->icon, v.toString(), Icon, true);
    else if (role == "loading") apply(t->loading, v.toBool(), Loading);
    else if (role == "audible") apply(t->audible, v.toBool(), Audible);
    else if (role == "muted") apply(t->muted, v.toBool(), Muted);
    else if (role == "keepAlive") apply(t->keepAlive, v.toBool(), KeepAlive);
    else if (role == "life") apply(t->life, Tab::Life(v.toInt()), Life);
    else if (role == "zoom") apply(t->zoom, v.toDouble(), Zoom, true);
    else if (role == "pid") apply(t->pid, v.toLongLong(), Pid);
    else qWarning("TabModel: rol desconocido %s", qPrintable(role));
}

QVariant TabModel::get(int id, const QString &role) const
{
    const int row = indexOf(id);
    const int r = roleNames().key(role.toUtf8(), -1);
    return row < 0 || r < 0 ? QVariant() : data(index(row), r);
}

QList<SuspendAction> TabModel::planSuspension(qint64 now, const SuspendRules &rules) const
{
    QList<SuspendAction> plan;
    if (!rules.enabled)
        return plan;
    QList<const Tab *> pressure;
    for (const Tab &t : m_tabs) {
        if (t.id == m_current || t.life == Tab::Dormant || t.life == Tab::Discarded)
            continue;
        if (t.audible || t.loading || t.keepAlive)
            continue;
        const QString host = UrlTools::prettyHost(t.url);
        const bool excepted = std::any_of(rules.exceptions.begin(), rules.exceptions.end(), [&](const QString &e) {
            return host == e || host.endsWith('.' + e);
        });
        if (excepted)
            continue;
        const qint64 idle = now - t.lastActive;
        if (!t.pinned && idle >= rules.discardAfterMs)
            plan << SuspendAction{t.id, Tab::Discarded};
        else {
            if (t.life == Tab::Active && idle >= rules.freezeAfterMs)
                plan << SuspendAction{t.id, Tab::Frozen};
            if (!t.pinned && idle >= rules.freezeAfterMs)
                pressure << &t;
        }
    }
    // Con poca RAM se descarta de a una, empezando por la que hace más que no se usa.
    if (rules.memoryPressure && !pressure.isEmpty()) {
        const Tab *oldest = *std::min_element(pressure.begin(), pressure.end(),
            [](const Tab *a, const Tab *b) { return a->lastActive < b->lastActive; });
        plan.removeIf([&](const SuspendAction &a) { return a.id == oldest->id; });
        plan << SuspendAction{oldest->id, Tab::Discarded};
    }
    return plan;
}

QJsonObject TabModel::toJson() const
{
    QJsonArray list;
    int current = 0;
    for (const Tab &t : m_tabs) {
        if (t.url.isEmpty())
            continue;
        if (t.id == m_current)
            current = int(list.size());
        list << tabJson(t);
    }
    return {{"tabs", list}, {"current", current}};
}

int TabModel::restore(const QJsonObject &json)
{
    const QJsonArray list = json["tabs"].toArray();
    QList<int> ids;
    for (const auto &v : list) {
        const QJsonObject o = v.toObject();
        const QUrl url(o["url"].toString());
        if (!url.isValid() || url.isEmpty())
            continue;
        QVariantMap options = o.toVariantMap();
        options["background"] = true;
        ids << add(url, options);
    }
    if (!ids.isEmpty())
        activate(ids[std::clamp(json["current"].toInt(), 0, int(ids.size()) - 1)]);
    return int(ids.size());
}

QVariant TabModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= count())
        return {};
    const Tab &t = m_tabs[index.row()];
    switch (role) {
    case TabId: return t.id;
    case Url: return t.url;
    case Title: return t.title;
    case Icon: return t.icon;
    case Loading: return t.loading;
    case Pinned: return t.pinned;
    case Audible: return t.audible;
    case Muted: return t.muted;
    case Life: return int(t.life);
    case Zoom: return t.zoom;
    case Pid: return t.pid;
    case KeepAlive: return t.keepAlive;
    case Current: return t.id == m_current;
    }
    return {};
}

QHash<int, QByteArray> TabModel::roleNames() const
{
    return {{TabId, "tabId"}, {Url, "url"}, {Title, "title"}, {Icon, "icon"}, {Loading, "loading"},
            {Pinned, "pinned"}, {Audible, "audible"}, {Muted, "muted"}, {Life, "life"}, {Zoom, "zoom"},
            {Pid, "pid"}, {KeepAlive, "keepAlive"}, {Current, "current"}};
}
