#pragma once
#include <QHash>
#include <QJSValue>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QObject>
#include <QTimer>
#include <QVariantList>

class QWebEnginePage;
class QWebEngineProfile;

// Traducción en el equipo, con los modelos de Firefox. El texto de las páginas no sale:
// lo único que se baja son los modelos, una vez por idioma. El proceso que traduce se
// crea al usarlo y se cierra a los 30 segundos sin trabajo: mientras
// traduce ocupa unos 650 MB.
class Translator : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int progress READ progress NOTIFY progressChanged) // descarga, 0 a 100; -1 si no hay
    Q_PROPERTY(QVariantList languages READ languages CONSTANT)
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
public:
    explicit Translator(const QString &dataDir, QObject *parent = nullptr);
    ~Translator() override;
    static void registerScheme(); // antes de crear la aplicación

    int progress() const { return m_progress; }
    bool running() const { return m_page; }
    static QVariantList languages();
    Q_INVOKABLE static QString name(const QString &code);
    Q_INVOKABLE QString systemLanguage() const;
    // Si ya están los modelos para traducir sin descargar nada.
    Q_INVOKABLE bool installed(const QString &from, const QString &to) const;
    Q_INVOKABLE double diskMb() const;
    Q_INVOKABLE void removeModels();
    // texts puede llevar etiquetas HTML simples. done(textos, error).
    Q_INVOKABLE void translate(const QString &owner, const QString &from, const QString &to, const QStringList &texts, const QJSValue &done);
    Q_INVOKABLE void cancel(const QString &owner);
    // Los mismos pasos que usa translate(), separados para probarlos.
    static QStringList pairs(const QString &from, const QString &to);
    static QJsonObject pick(const QJsonObject &registry, const QString &pair);

signals:
    void progressChanged();
    void runningChanged();

private:
    struct Job { int id; QString owner, from, to; QStringList texts; QJSValue done; bool sent = false; };
    struct Part { QString pair, name; QUrl url; };
    void advance();
    bool prepare(const QStringList &pairs); // true si ya se puede traducir
    void openRegistry(std::function<void()> then);
    void fetchNext();
    void fail(const QString &message, const QString &pair = {});
    void startPage();
    void stopPage();
    void heard(const QJsonObject &message);
    void finish(int id, const QStringList &texts, const QString &error);
    void setProgress(int p);
    QString folder(const QString &pair) const { return m_dir + '/' + pair; }

    QString m_dir;
    QJsonObject m_registry;
    QList<Job> m_jobs;
    QList<Part> m_parts;
    int m_partsTotal = 0, m_next = 0, m_progress = -1;
    bool m_fetching = false, m_ready = false;
    QNetworkAccessManager m_net;
    QWebEngineProfile *m_profile = nullptr;
    QWebEnginePage *m_page = nullptr;
    QTimer m_idle;
};
