#pragma once
#include <QObject>
#include <QUrl>
#include <QVariantList>

class BookmarkStore;
class HistoryStore;

// Trae marcadores e historial de otros navegadores instalados. Solo lee, y sobre una copia:
// el otro navegador puede estar abierto. Las contraseñas no se tocan: cada navegador las cifra
// con su propia clave, y se pasan con el archivo que él mismo exporta (Vault::importCsv).
class Importer : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
public:
    struct Mark { QUrl url; QString title, folder; qint64 at = 0; };
    struct Visit { QUrl url; QString title; qint64 at = 0; };
    struct Haul { QList<Mark> marks; QList<Visit> visits; QString error; };

    Importer(BookmarkStore *bookmarks, HistoryStore *history, QObject *parent = nullptr) : QObject(parent), m_bookmarks(bookmarks), m_history(history) {}
    bool busy() const { return m_busy; }
    // [{path, name, profile, kind}]
    Q_INVOKABLE QVariantList sources() const { return find(homeRoots()); }
    Q_INVOKABLE void run(const QVariantMap &source, bool bookmarks, bool history);

    struct Root { QString name, kind, path; };
    static QList<Root> homeRoots();
    static QVariantList find(const QList<Root> &roots);
    static Haul read(const QString &kind, const QString &path, bool bookmarks, bool history);

signals:
    void busyChanged();
    void finished(int bookmarks, int visits, const QString &error);

private:
    BookmarkStore *m_bookmarks;
    HistoryStore *m_history;
    bool m_busy = false;
};
