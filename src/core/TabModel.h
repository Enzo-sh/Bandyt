#pragma once
#include <QAbstractListModel>
#include <QJsonObject>
#include <QUrl>
#include <QVariantMap>

struct Tab
{
    // Dormant: restaurada o abierta sin cargar; todavía no tiene motor.
    // Active / Frozen / Discarded: estados del ciclo de vida de Chromium.
    enum Life { Dormant, Active, Frozen, Discarded };
    int id = 0;
    QUrl url;
    QString title, icon;
    bool loading = false, pinned = false, audible = false, muted = false;
    bool keepAlive = false; // el usuario pidió no suspenderla
    Life life = Dormant;
    double zoom = 1.0;
    qint64 pid = 0;
    qint64 lastActive = 0;
    qint64 openerId = 0;
    int group = 0;   // 0: sin grupo
    int partner = 0; // la otra pestaña de una vista dividida
};

struct TabGroup
{
    int id = 0;
    QString name, color;
    bool collapsed = false;
};

struct SuspendRules
{
    bool enabled = true;
    qint64 freezeAfterMs = 60'000;
    qint64 discardAfterMs = 600'000;
    bool memoryPressure = false;
    QStringList exceptions; // dominios que nunca se suspenden
};

struct SuspendAction { int id; Tab::Life target; };

// Pestañas de una ventana. Es la única fuente de verdad: la interfaz y el motor
// leen y escriben acá, y no se conocen entre sí.
class TabModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int currentId READ currentId WRITE activate NOTIFY currentChanged)
    Q_PROPERTY(int currentIndex READ currentIndex NOTIFY currentChanged)
    Q_PROPERTY(int pinnedCount READ pinnedCount NOTIFY countChanged)
    Q_PROPERTY(int splitId READ splitId NOTIFY splitChanged) // pareja de la actual, o 0
    Q_PROPERTY(QVariantList groupList READ groups NOTIFY groupsChanged)
    Q_PROPERTY(bool canReopen READ canReopen NOTIFY closedChanged)
public:
    enum Role { TabId = Qt::UserRole + 1, Url, Title, Icon, Loading, Pinned, Audible, Muted, Life, Zoom, Pid,
                KeepAlive, Current, GroupId, GroupName, GroupColor, GroupFirst, GroupCollapsed, GroupSize, Partner };
    explicit TabModel(QObject *parent = nullptr) : QAbstractListModel(parent) {}

    int count() const { return int(m_tabs.size()); }
    int currentId() const { return m_current; }
    int currentIndex() const { return indexOf(m_current); }
    int pinnedCount() const;
    bool canReopen() const { return !m_closed.isEmpty(); }
    const QList<Tab> &tabs() const { return m_tabs; }

    int rowCount(const QModelIndex &p = {}) const override { return p.isValid() ? 0 : count(); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    // options: background, openerId, title, pinned, icon, zoom
    Q_INVOKABLE int add(const QUrl &url, const QVariantMap &options = {});
    Q_INVOKABLE void close(int id);
    Q_INVOKABLE void closeOthers(int id);
    Q_INVOKABLE void closeToRight(int id);
    Q_INVOKABLE void activate(int id);
    Q_INVOKABLE void activateIndex(int index);
    Q_INVOKABLE void step(int delta);
    Q_INVOKABLE void move(int from, int to);
    Q_INVOKABLE void setPinned(int id, bool pinned);
    Q_INVOKABLE int reopenClosed();
    Q_INVOKABLE int duplicate(int id);
    Q_INVOKABLE void set(int id, const QString &role, const QVariant &value);
    Q_INVOKABLE QVariant get(int id, const QString &role) const;
    Q_INVOKABLE int idAt(int index) const { return index >= 0 && index < count() ? m_tabs[index].id : 0; }
    Q_INVOKABLE int indexOf(int id) const;
    // ---- Grupos. Sus pestañas están siempre juntas. ----
    Q_INVOKABLE int createGroup(int id, const QString &name = {});
    Q_INVOKABLE void addToGroup(int id, int group);
    Q_INVOKABLE void ungroup(int id);
    Q_INVOKABLE void dissolveGroup(int group);
    Q_INVOKABLE void closeGroup(int group);
    Q_INVOKABLE void setGroup(int group, const QString &name, const QString &color);
    Q_INVOKABLE void setCollapsed(int group, bool collapsed);
    Q_INVOKABLE QVariantList groups() const; // [{id, name, color, collapsed, size}]

    // ---- Vista dividida: dos pestañas vecinas que se ven a la vez. ----
    int splitId() const;
    Q_INVOKABLE void split(int id, int with);
    Q_INVOKABLE void unsplit(int id);

    Q_INVOKABLE void forgetClosed() { m_closed.clear(); emit closedChanged(); }

    // Decide qué pestañas congelar o descartar. Función pura: no toca el modelo.
    QList<SuspendAction> planSuspension(qint64 now, const SuspendRules &rules) const;

    QJsonObject toJson() const;
    // Devuelve la cantidad de pestañas recuperadas.
    int restore(const QJsonObject &json);
    static qint64 clockMs();

signals:
    void countChanged();
    void currentChanged();
    void closedChanged();
    void splitChanged();
    void groupsChanged();
    void emptied();
    void sessionDirty();
    void aboutToClose(int id);

private:
    Tab *find(int id);
    void notify(int row, QList<int> roles = {});
    void removeAt(int row);
    TabGroup *findGroup(int id);
    const TabGroup *findGroup(int id) const { return const_cast<TabModel *>(this)->findGroup(id); }
    void relocate(int from, int to); // mueve sin revisar reglas
    void settleGroup(int row);       // tras moverla, entra o sale del grupo según sus vecinas
    void refreshGroups();
    bool m_hadGroups = false;
    QList<TabGroup> m_groups;
    QList<Tab> m_tabs;
    QList<QJsonObject> m_closed;
    int m_current = 0;
    static int s_nextId;
};
