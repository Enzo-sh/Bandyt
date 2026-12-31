#pragma once
#include "Database.h"
#include <QAbstractListModel>
#include "TabModel.h"

class UrlTools;

// Sugerencias locales de la barra de direcciones: pestañas abiertas, marcadores
// e historial. No consulta ningún servidor mientras se escribe.
class SuggestionModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(TabModel *tabs MEMBER m_tabs)
public:
    enum Role { Kind = Qt::UserRole + 1, Url, Title, Icon, TabId };
    explicit SuggestionModel(QObject *parent = nullptr) : QAbstractListModel(parent) {}
    static void setSources(Database *db, UrlTools *urls) { s_db = db; s_urls = urls; }
    int count() const { return int(m_rows.size()); }
    int rowCount(const QModelIndex &p = {}) const override { return p.isValid() ? 0 : count(); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void search(const QString &text);
    Q_INVOKABLE void clear();
    Q_INVOKABLE QVariantMap at(int row) const;
    // Completa un dominio ya visitado: "wiki" -> "wikipedia.org"
    Q_INVOKABLE QString completion(const QString &typed) const;

signals:
    void countChanged();

private:
    struct Row { QString kind, url, title, icon; int tabId = 0; };
    static Database *s_db;
    static UrlTools *s_urls;
    TabModel *m_tabs = nullptr;
    QList<Row> m_rows;
};
