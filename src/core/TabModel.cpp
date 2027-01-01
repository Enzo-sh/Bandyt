#include "TabModel.h"
#include "UrlTools.h"
#include <QElapsedTimer>
#include <QHash>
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
        t.group = m_tabs[opener].group;
    }
    if (row > 0 && row < count() && m_tabs[row - 1].partner == m_tabs[row].id)
        ++row; // no se mete entre las dos mitades de una vista dividida
    const int before = row > 0 ? m_tabs[row - 1].group : 0, after = row < count() ? m_tabs[row].group : 0;
    if (before && before == after)
        t.group = before; // en el medio de un grupo no puede quedar una ajena
    else if (t.group != before && t.group != after)
        t.group = 0;
    beginInsertRows({}, row, row);
    m_tabs.insert(row, t);
    endInsertRows();
    refreshGroups();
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
    if (TabGroup *g = findGroup(next->group); g && g->collapsed) {
        g->collapsed = false;
        refreshGroups();
    }
    notify(previous, {Current});
    notify(indexOf(id), {Current});
    emit currentChanged();
    emit splitChanged();
    emit sessionDirty();
}

void TabModel::activateIndex(int i)
{
    if (i >= 0 && i < count())
        activate(m_tabs[i].id);
}

void TabModel::step(int delta)
{
    // Las de un grupo plegado se saltean.
    for (int i = currentIndex(), n = 1; n < count(); ++n) {
        i = (i + delta + count()) % count();
        const TabGroup *g = findGroup(m_tabs[i].group);
        if (!g || !g->collapsed)
            return activate(m_tabs[i].id);
    }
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
    if (t.partner)
        unsplit(t.id);
    if (t.id == m_current && indexOf(t.partner) >= 0) {
        activate(t.partner); // de una vista dividida queda la otra mitad
    } else if (t.id == m_current && count() > 1) {
        // Hija de otra pestaña: se vuelve a la madre. Si no, a la vecina.
        const int opener = indexOf(int(t.openerId));
        const int next = opener >= 0 ? opener : (row + 1 < count() ? row + 1 : row - 1);
        activate(m_tabs[next].id);
    }
    beginRemoveRows({}, row, row);
    m_tabs.removeAt(row);
    endRemoveRows();
    refreshGroups();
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
    if (to > from && to + 1 < count() && m_tabs[to].partner == m_tabs[to + 1].id)
        ++to; // salta la vista dividida entera
    else if (to < from && to > 0 && m_tabs[to - 1].partner == m_tabs[to].id)
        --to;
    if (from == to)
        return;
    relocate(from, to);
    settleGroup(to);
    if (m_tabs[to].partner && std::abs(indexOf(m_tabs[to].partner) - to) > 1)
        unsplit(m_tabs[to].id);
    emit currentChanged();
    emit sessionDirty();
}

void TabModel::setPinned(int id, bool pinned)
{
    const int row = indexOf(id);
    if (row < 0 || m_tabs[row].pinned == pinned)
        return;
    const int target = pinned ? pinnedCount() : pinnedCount() - 1;
    unsplit(id);
    m_tabs[row].pinned = pinned;
    m_tabs[row].group = 0;
    notify(row, {Pinned});
    relocate(row, target);
    refreshGroups();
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

void TabModel::relocate(int from, int to)
{
    if (from == to)
        return;
    beginMoveRows({}, from, from, {}, to > from ? to + 1 : to);
    m_tabs.move(from, to);
    endMoveRows();
}

// ---------- Grupos ----------
static const QStringList kGroupColors{"#1F7DFF", "#16A37B", "#E0A21B", "#E5568C", "#8B6CF6", "#19A7CE", "#8C93A8"};

TabGroup *TabModel::findGroup(int id)
{
    for (TabGroup &g : m_groups)
        if (id && g.id == id)
            return &g;
    return nullptr;
}

void TabModel::refreshGroups()
{
    if (m_groups.isEmpty() && !m_hadGroups)
        return;
    m_groups.removeIf([this](const TabGroup &g) { return std::none_of(m_tabs.begin(), m_tabs.end(), [&](const Tab &t) { return t.group == g.id; }); });
    if (!m_tabs.isEmpty())
        emit dataChanged(index(0), index(count() - 1), {GroupId, GroupName, GroupColor, GroupFirst, GroupCollapsed, GroupSize});
    m_hadGroups = !m_groups.isEmpty();
    emit groupsChanged();
}

void TabModel::settleGroup(int row)
{
    const int before = row > 0 ? m_tabs[row - 1].group : 0, after = row + 1 < count() ? m_tabs[row + 1].group : 0;
    int &own = m_tabs[row].group;
    const bool alone = std::count_if(m_tabs.begin(), m_tabs.end(), [&](const Tab &t) { return t.group == own; }) == 1;
    if (before && before == after)
        own = before;
    else if (own && !alone && own != before && own != after)
        own = 0;
    refreshGroups();
}

int TabModel::createGroup(int id, const QString &name)
{
    const int row = indexOf(id);
    if (row < 0)
        return 0;
    ungroup(id);
    setPinned(id, false);
    TabGroup g;
    g.id = s_nextId++;
    g.name = name;
    // El primer color que no esté en uso.
    g.color = kGroupColors[m_groups.size() % kGroupColors.size()];
    for (const QString &c : kGroupColors)
        if (std::none_of(m_groups.begin(), m_groups.end(), [&](const TabGroup &x) { return x.color == c; })) {
            g.color = c;
            break;
        }
    m_groups << g;
    find(id)->group = g.id;
    refreshGroups();
    emit sessionDirty();
    return g.id;
}

void TabModel::addToGroup(int id, int group)
{
    Tab *t = find(id);
    if (!t || !findGroup(group) || t->group == group)
        return;
    setPinned(id, false);
    ungroup(id);
    int last = -1;
    for (int i = 0; i < count(); ++i)
        if (m_tabs[i].group == group)
            last = i;
    const int from = indexOf(id);
    const int to = from < last ? last : last + 1;
    relocate(from, to);
    m_tabs[to].group = group;
    if (m_tabs[to].partner && std::abs(indexOf(m_tabs[to].partner) - to) > 1)
        unsplit(id);
    refreshGroups();
    emit currentChanged();
    emit sessionDirty();
}

void TabModel::ungroup(int id)
{
    const int row = indexOf(id);
    if (row < 0 || !m_tabs[row].group)
        return;
    // Sale por el final del grupo, para no partirlo.
    int last = row;
    while (last + 1 < count() && m_tabs[last + 1].group == m_tabs[row].group)
        ++last;
    m_tabs[row].group = 0;
    relocate(row, last);
    if (m_tabs[last].partner && std::abs(indexOf(m_tabs[last].partner) - last) > 1)
        unsplit(id);
    refreshGroups();
    emit currentChanged();
    emit sessionDirty();
}

void TabModel::dissolveGroup(int group)
{
    if (!findGroup(group))
        return;
    for (Tab &t : m_tabs)
        if (t.group == group)
            t.group = 0;
    emit dataChanged(index(0), index(count() - 1), {GroupId, GroupName, GroupColor, GroupFirst, GroupCollapsed, GroupSize});
    refreshGroups();
    emit sessionDirty();
}

void TabModel::closeGroup(int group)
{
    if (!findGroup(group))
        return;
    QList<int> ids;
    for (const Tab &t : std::as_const(m_tabs))
        if (t.group == group)
            ids << t.id;
    for (const int id : std::as_const(ids))
        close(id);
}

void TabModel::setGroup(int group, const QString &name, const QString &color)
{
    if (TabGroup *g = findGroup(group)) {
        g->name = name.trimmed();
        g->color = color;
        refreshGroups();
        emit sessionDirty();
    }
}

void TabModel::setCollapsed(int group, bool collapsed)
{
    TabGroup *g = findGroup(group);
    if (!g || g->collapsed == collapsed)
        return;
    if (collapsed && find(m_current) && find(m_current)->group == group) {
        // La activa no puede quedar escondida: pasa a la más cercana de afuera.
        int next = -1;
        for (int i = 0; i < count(); ++i) {
            const TabGroup *other = findGroup(m_tabs[i].group);
            if (m_tabs[i].group != group && !(other && other->collapsed) && (next < 0 || std::abs(i - currentIndex()) < std::abs(next - currentIndex())))
                next = i;
        }
        if (next < 0)
            return;
        activate(m_tabs[next].id);
    }
    g->collapsed = collapsed;
    refreshGroups();
    emit sessionDirty();
}

QVariantList TabModel::groups() const
{
    QVariantList out;
    for (const TabGroup &g : m_groups)
        out << QVariantMap{{"id", g.id}, {"name", g.name}, {"color", g.color}, {"collapsed", g.collapsed},
                           {"size", int(std::count_if(m_tabs.begin(), m_tabs.end(), [&](const Tab &t) { return t.group == g.id; }))}};
    return out;
}

// ---------- Vista dividida ----------
int TabModel::splitId() const
{
    const int i = currentIndex();
    return i < 0 ? 0 : m_tabs[i].partner;
}

void TabModel::split(int id, int with)
{
    if (id == with || indexOf(id) < 0 || indexOf(with) < 0)
        return;
    unsplit(id);
    unsplit(with);
    setPinned(with, false);
    setPinned(id, false);
    // La segunda va a la derecha de la primera, y en su mismo grupo.
    int from = indexOf(with), anchor = indexOf(id);
    relocate(from, from < anchor ? anchor : anchor + 1);
    find(with)->group = find(id)->group;
    find(id)->partner = with;
    find(with)->partner = id;
    refreshGroups();
    notify(indexOf(id), {Partner});
    notify(indexOf(with), {Partner});
    emit currentChanged();
    emit splitChanged();
    emit sessionDirty();
}

void TabModel::unsplit(int id)
{
    Tab *t = find(id);
    if (!t || !t->partner)
        return;
    const int other = t->partner;
    t->partner = 0;
    if (Tab *o = find(other)) {
        o->partner = 0;
        o->lastActive = clockMs();
    }
    notify(indexOf(id), {Partner});
    notify(indexOf(other), {Partner});
    emit splitChanged();
    emit sessionDirty();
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
        if (t.id == m_current || t.partner == m_current || t.life == Tab::Dormant || t.life == Tab::Discarded)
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
        QJsonObject o = tabJson(t);
        if (t.group)
            o["group"] = t.group;
        if (t.partner && indexOf(t.partner) == indexOf(t.id) + 1)
            o["split"] = true; // con la siguiente
        list << o;
    }
    QJsonArray groups;
    for (const TabGroup &g : m_groups)
        groups << QJsonObject{{"id", g.id}, {"name", g.name}, {"color", g.color}, {"collapsed", g.collapsed}};
    QJsonObject out{{"tabs", list}, {"current", current}};
    if (!groups.isEmpty())
        out["groups"] = groups;
    return out;
}

int TabModel::restore(const QJsonObject &json)
{
    const QJsonArray list = json["tabs"].toArray();
    QList<int> ids;
    QHash<int, int> groups; // número guardado -> número nuevo
    for (const auto &v : json["groups"].toArray()) {
        const QJsonObject o = v.toObject();
        const TabGroup g{s_nextId++, o["name"].toString(), o["color"].toString(kGroupColors[0]), o["collapsed"].toBool()};
        groups[o["id"].toInt()] = g.id;
        m_groups << g;
    }
    QList<std::pair<int, int>> halves;
    for (const auto &v : list) {
        const QJsonObject o = v.toObject();
        const QUrl url(o["url"].toString());
        if (!url.isValid() || url.isEmpty())
            continue;
        QVariantMap options = o.toVariantMap();
        options["background"] = true;
        // add() limpia los grupos vacíos: se vuelven a poner con su primera pestaña.
        const QList<TabGroup> known = m_groups;
        ids << add(url, options);
        if (!halves.isEmpty() && !halves.last().second)
            halves.last().second = ids.last();
        if (o["split"].toBool())
            halves << std::pair(ids.last(), 0);
        m_groups = known;
        find(ids.last())->group = groups.value(o["group"].toInt());
    }
    refreshGroups();
    for (const auto &[a, b] : std::as_const(halves))
        split(a, b);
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
    case Partner: return t.partner;
    case GroupId: return t.group;
    case GroupFirst: return t.group && (index.row() == 0 || m_tabs[index.row() - 1].group != t.group);
    case GroupName: case GroupColor: case GroupCollapsed: {
        const TabGroup *g = findGroup(t.group);
        return role == GroupCollapsed ? QVariant(g && g->collapsed) : g ? QVariant(role == GroupName ? g->name : g->color) : QVariant(QString());
    }
    case GroupSize: return t.group ? int(std::count_if(m_tabs.begin(), m_tabs.end(), [&](const Tab &x) { return x.group == t.group; })) : 0;
    }
    return {};
}

QHash<int, QByteArray> TabModel::roleNames() const
{
    return {{TabId, "tabId"}, {Url, "url"}, {Title, "title"}, {Icon, "icon"}, {Loading, "loading"},
            {Pinned, "pinned"}, {Audible, "audible"}, {Muted, "muted"}, {Life, "life"}, {Zoom, "zoom"},
            {Pid, "pid"}, {KeepAlive, "keepAlive"}, {Current, "current"}, {Partner, "partner"}, {GroupId, "groupId"},
            {GroupName, "groupName"}, {GroupColor, "groupColor"}, {GroupFirst, "groupFirst"}, {GroupCollapsed, "groupCollapsed"},
            {GroupSize, "groupSize"}};
}
