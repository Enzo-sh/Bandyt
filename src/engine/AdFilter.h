#pragma once
#include <QByteArray>
#include <QStringList>
#include <QVector>
#include <memory>

// Filtro de anuncios con la sintaxis de EasyList y Adblock Plus. Se compila una vez a
// tablas ordenadas y después es inmutable: consultar un pedido no reserva memoria de más.
// No admite reglas que modifican respuestas ni guiones inyectados: se saltean.
class AdFilter
{
public:
    enum Type : quint16 { Script = 1, Image = 2, Style = 4, Xhr = 8, Frame = 16, Font = 32, Media = 64, Socket = 128, Ping = 256, Object = 512, Other = 1024, Any = 2047 };
    struct Page { bool allow = false, keepElements = false, keepGeneric = false; };

    static std::shared_ptr<const AdFilter> compile(const QList<QByteArray> &lists);
    // url en minúsculas; page es el dominio de la página.
    bool blocks(const QByteArray &url, const QByteArray &host, const QByteArray &page, quint16 type, bool thirdParty) const;
    Page page(const QByteArray &url, const QByteArray &host) const;
    // Selectores a ocultar: los del sitio y los genéricos complejos...
    QStringList selectors(const QByteArray &host, const Page &page) const;
    // ...y los genéricos simples que de verdad aparecen en la página (".clase", "#id").
    QStringList present(const QStringList &names, const QByteArray &host, const Page &page) const;
    int count() const { return m_count; }
    qint64 bytes() const;

private:
    enum Flag : quint8 { Third = 1, First = 2, HostAnchor = 4, StartAnchor = 8, EndAnchor = 16 };
    enum Scope : quint8 { Request, AllowPage, KeepElements, KeepGeneric };
    struct Rule { quint32 text = 0, domains = 0; quint16 length = 0, domainsLength = 0, types = Any; quint8 flags = 0, scope = Request; };
    struct Hide { quint64 domain; quint32 text; quint16 length; quint32 domains; quint16 domainsLength; };
    struct Index { QVector<Rule> rules; QVector<quint64> tokens; QVector<quint32> loose; };

    void parse(const QByteArray &list);
    void network(QByteArrayView line);
    void element(QByteArrayView line, qsizetype mark, bool exception);
    quint32 store(QByteArrayView text);
    QByteArrayView text(quint32 at, quint16 length) const { return QByteArrayView(m_text).sliced(at, length); }
    void build(Index &index) const;
    bool search(const Index &index, const QByteArray &url, const QByteArray &host, const QByteArray &page, quint16 type, bool third) const;
    bool matches(const Rule &rule, const QByteArray &url, const QByteArray &host, const QByteArray &page) const;
    QStringList excepted(const QByteArray &host) const;

    QByteArray m_text;
    QVector<quint64> m_hosts, m_thirdHosts, m_generic;
    Index m_block, m_allow;
    QVector<Rule> m_pages;
    QVector<Hide> m_hide, m_keep; // ordenados por dominio
    QStringList m_complex;
    int m_count = 0;
};
