#pragma once
#include <QAbstractListModel>
#include <QJSValue>
#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPointer>
#include <QProcess>
#include <QTimer>
#include <QUrl>
#include <functional>

// Quickzap: la IA local del usuario. Bandyt la enciende al usarla, habla con su
// API en 127.0.0.1 y la apaga tras un rato sin uso. Nada sale del equipo.
class Assistant : public QObject
{
    Q_OBJECT
    Q_PROPERTY(State state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString detail READ detail NOTIFY stateChanged)
    Q_PROPERTY(QString model READ model NOTIFY stateChanged)
    Q_PROPERTY(QString recommended READ recommended NOTIFY stateChanged) // el mejor modelo para este equipo
    Q_PROPERTY(int download READ download NOTIFY downloadChanged)        // 0 a 100, o -1 si no hay descarga
    Q_PROPERTY(QUrl address READ address NOTIFY stateChanged)
    Q_PROPERTY(bool available READ available CONSTANT)
    Q_PROPERTY(bool webOpen MEMBER m_webOpen) // su interfaz web está abierta en una pestaña
public:
    enum State { Off, Starting, NoOllama, OllamaStopped, NoModel, Ready, Failed };
    Q_ENUM(State)
    Assistant(const QString &dataDir, QObject *parent = nullptr);
    ~Assistant() override;

    State state() const { return m_state; }
    QString detail() const { return m_detail; }
    QString model() const { return m_model; }
    QString recommended() const { return m_recommended; }
    int download() const { return m_download; }
    QUrl address() const { return m_address; }
    bool available() const { return !m_folder.isEmpty(); }

    Q_INVOKABLE void start();
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void startOllama();
    // Descarga el modelo si falta y lo deja elegido.
    Q_INVOKABLE void useModel(const QString &name);
    Q_INVOKABLE void cancelDownload();
    // Pedido a la API de Quickzap. done(datos, error): error vacío si salió bien.
    Q_INVOKABLE void call(const QString &method, const QString &path, const QJsonObject &body = {}, const QJSValue &done = {});
    // Suma a la memoria un archivo de texto o la memoria que compartió otra persona.
    Q_INVOKABLE void addFile(const QUrl &file, const QJSValue &done);
    Q_INVOKABLE bool save(const QUrl &file, const QVariantMap &data);
    // Suelta la memoria del modelo sin esperar a que venza. No corta una respuesta en curso.
    Q_INVOKABLE void rest();
    // Pregunta que llega de un teléfono vinculado. Avisa cada parte de la respuesta; la última trae "fin".
    // Borrar lo que devuelve corta la respuesta.
    using Part = std::function<void(const QJsonObject &)>;
    QObject *relay(const QJsonObject &question, const Part &part);
    void markUsed() { m_used = true; }
    void touch() { m_idle.start(); }
    void setBusy(bool busy) { m_busy += busy ? 1 : -1; touch(); }
    QNetworkAccessManager *net() { return &m_net; }
    QNetworkRequest request(const QString &path) const;

signals:
    void stateChanged();
    void downloadChanged();
    void downloadFailed(const QString &message);

private:
    void choose(const QString &model);
    void setDownload(int percent);
    void set(State s, const QString &detail = {});
    void probe(int port, int triesLeft);
    void launch();
    void end();
    QString m_folder, m_data, m_detail, m_model, m_recommended;
    QStringList m_installed;
    QPointer<QNetworkReply> m_pull;
    QByteArray m_pullBuffer;
    int m_download = -1;
    QUrl m_address;
    State m_state = Off;
    QProcess m_process;
    QNetworkAccessManager m_net;
    QTimer m_idle;
    int m_busy = 0;
    bool m_used = false; // el modelo puede estar cargado
    bool m_webOpen = false;
};

// Una conversación. Cada panel o página tiene la suya.
class AssistantChat : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool ephemeral MEMBER m_ephemeral) // ventana privada: se borra al terminar
public:
    enum Role { Mine = Qt::UserRole + 1, Body, Html, Failed, Working, Sources, Lesson, Stage };
    explicit AssistantChat(QObject *parent = nullptr);
    ~AssistantChat() override;
    static void setAssistant(Assistant *a) { s_assistant = a; }

    int count() const { return int(m_rows.size()); }
    bool busy() const { return !m_reply.isNull() || !m_queued.isEmpty() || !m_waiting.isEmpty(); }
    int rowCount(const QModelIndex &p = {}) const override { return p.isValid() ? 0 : count(); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    // El texto de la página va aparte: Quickzap lo trata como material de consulta, no como instrucciones.
    Q_INVOKABLE void ask(const QString &question, const QString &pageTitle = {}, const QString &pageText = {});
    // Sobre varias pestañas a la vez: [{title, url, text}].
    Q_INVOKABLE void askPages(const QString &question, const QVariantList &pages);
    // Respuesta de una búsqueda, con los resultados que ya están en pantalla. No queda guardada.
    Q_INVOKABLE void search(const QString &query, const QVariantList &results);
    Q_INVOKABLE void stop();
    Q_INVOKABLE void clear();

    // Resultados que pidió searchNeeded: completan la respuesta que quedó esperando.
    Q_INVOKABLE void provide(const QVariantList &results);
    // Resultados que pidió proofNeeded: con ellos se corrobora la corrección.
    Q_INVOKABLE void corroborate(int fact, const QVariantList &results);
    Q_INVOKABLE void confirm(int fact);

    // Markdown a HTML sin etiquetas ajenas ni imágenes remotas.
    // Las citas [1] llevan a la fuente con ese número.
    static QString render(const QString &markdown, const QVariantList &sources = {});

signals:
    void countChanged();
    void busyChanged();
    void nothingFound(); // la búsqueda no tiene respuesta en los resultados
    void searchNeeded(const QString &query);
    void proofNeeded(int fact, const QString &query);

private:
    struct Row { bool mine; QString text; bool failed = false; bool working = false; mutable QString html; QVariantList sources; QVariantMap lesson; };
    void send();
    void settle(int fact, const QVariantMap &lesson);
    void check(int fact, const QString &action, const QJsonObject &body);
    void consume();
    void finish(const QString &error = {});
    void notifyLast();
    void forget();
    static Assistant *s_assistant;
    QList<Row> m_rows;
    QPointer<QNetworkReply> m_reply;
    QByteArray m_buffer;
    QString m_queued;
    QJsonObject m_page;
    QJsonArray m_pages;
    QJsonArray m_results;
    bool m_searching = false, m_withResults = false;
    QString m_waiting; // pregunta que espera resultados del buscador
    QTimer m_paint;
    qint64 m_conversation = 0;
    bool m_ephemeral = false;
};
