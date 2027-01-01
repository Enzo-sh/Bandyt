#pragma once
#include <QJsonArray>
#include <QObject>
#include <QTimer>
#include "TabModel.h"


// Guarda en disco las ventanas y pestañas abiertas. Escribe de forma atómica y
// agrupada, así un cierre brusco pierde como mucho el último segundo y medio.
class SessionStore : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int savedWindows READ savedWindows CONSTANT)
public:
    explicit SessionStore(const QString &path, QObject *parent = nullptr);
    int savedWindows() const { return int(m_saved.size()); }

    Q_INVOKABLE int restore(int window, TabModel *tabs);
    Q_INVOKABLE void track(TabModel *tabs);
    // Al cerrar la última ventana se conserva su contenido.
    Q_INVOKABLE void untrack(TabModel *tabs);
    // Congela la sesión: lo que haya ahora es lo que se va a restaurar.
    Q_INVOKABLE void finish();
    void save();
    // Direcciones abiertas en las ventanas normales: [{u, t}].
    QJsonArray openTabs() const;

private:
    QString m_path;
    QJsonArray m_saved;
    QList<TabModel *> m_windows;
    QTimer m_timer;
    bool m_finished = false;
};
