#include "AdFilter.h"
#include <QHash>
#include <QSet>
#include <algorithm>

static quint64 digest(QByteArrayView s)
{
    quint64 h = 14695981039346656037ull;
    for (const char c : s)
        h = (h ^ uchar(c)) * 1099511628211ull;
    return h ^ (h >> 29);
}

static bool word(char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '%'; }
static bool separator(char c) { return !word(c) && c != '_' && c != '-' && c != '.'; }
static bool has(const QVector<quint64> &v, quint64 x) { return std::binary_search(v.begin(), v.end(), x); }

// Recorre el dominio y sus padres: a.b.com, b.com.
template<typename F> static bool anyParent(QByteArrayView host, F f)
{
    for (qsizetype from = 0;;) {
        if (f(host.sliced(from)))
            return true;
        const qsizetype dot = host.indexOf('.', from);
        if (dot < 0)
            return false;
        from = dot + 1;
    }
}

static bool under(QByteArrayView host, QByteArrayView domain)
{
    return host.endsWith(domain) && (host.size() == domain.size() || host[host.size() - domain.size() - 1] == '.');
}

// "a.com|~b.a.com": con incluidos hay que estar en uno; los excluidos siempre mandan.
static bool allowedOn(QByteArrayView list, QByteArrayView page, char mark)
{
    bool wants = false, inside = false;
    for (qsizetype from = 0; from <= list.size();) {
        qsizetype end = list.indexOf(mark, from);
        if (end < 0)
            end = list.size();
        QByteArrayView d = list.sliced(from, end - from).trimmed();
        from = end + 1;
        if (d.isEmpty())
            continue;
        if (d[0] == '~') {
            if (under(page, d.sliced(1)))
                return false;
        } else {
            wants = true;
            inside = inside || under(page, d);
        }
    }
    return !wants || inside;
}

// Patrón con '*' (cualquier cosa) y '^' (separador o final) desde una posición fija.
static bool glob(const char *p, const char *pe, const char *s, const char *se, bool toEnd)
{
    const char *star = nullptr, *back = nullptr;
    for (;;) {
        if (p == pe) {
            if (!toEnd || s == se)
                return true;
        } else if (*p == '*') {
            star = ++p;
            back = s;
            continue;
        } else if (s < se && (*p == *s || (*p == '^' && separator(*s)))) {
            ++p;
            ++s;
            continue;
        } else if (s == se && *p == '^' && p + 1 == pe) {
            return true;
        }
        if (!star || back >= se)
            return false;
        p = star;
        s = ++back;
    }
}

quint32 AdFilter::store(QByteArrayView t)
{
    const auto at = quint32(m_text.size());
    m_text.append(t);
    return at;
}

void AdFilter::parse(const QByteArray &list)
{
    for (qsizetype from = 0; from < list.size();) {
        qsizetype end = list.indexOf('\n', from);
        if (end < 0)
            end = list.size();
        const QByteArrayView line = QByteArrayView(list).sliced(from, end - from).trimmed();
        from = end + 1;
        if (line.size() < 3 || line[0] == '!' || line[0] == '[' || line.size() > 2000)
            continue;
        // ##selector, #@#excepción. Las demás variantes (#?#, #$#, ##+js) necesitan código propio.
        const qsizetype hash = line.indexOf('#');
        if (hash >= 0 && hash + 2 < line.size()) {
            if (line[hash + 1] == '#') {
                element(line, hash, false);
                continue;
            }
            if (line.sliced(hash).startsWith("#@#")) {
                element(line, hash, true);
                continue;
            }
            if (line.sliced(hash).startsWith("#?#") || line.sliced(hash).startsWith("#$#") || line.sliced(hash).startsWith("#@"))
                continue;
        }
        network(line);
    }
}

void AdFilter::element(QByteArrayView line, qsizetype mark, bool exception)
{
    const QByteArrayView selector = line.sliced(mark + (exception ? 3 : 2)).trimmed();
    // Un '{' o '}' permitiría escribir reglas enteras; lo que empieza con '+' o '^' no es CSS.
    if (selector.isEmpty() || selector[0] == '+' || selector[0] == '^' || selector.contains('{') || selector.contains('}')
        || selector.contains(":-abp-") || selector.contains(":has-text") || selector.contains(":matches-") || selector.contains(":remove")
        || selector.contains(":style(") || selector.contains(":upward") || selector.contains(":xpath") || selector.contains("/*") || selector.size() > 900)
        return;
    const QByteArray domains = line.first(mark).toByteArray().toLower();
    bool anywhere = true; // solo excluidos, o nada
    for (const QByteArray &d : domains.split(','))
        anywhere = anywhere && (d.isEmpty() || d[0] == '~');
    ++m_count;
    if (anywhere && !exception) {
        const auto rest = selector.sliced(1);
        const bool simple = domains.isEmpty() && (selector[0] == '.' || selector[0] == '#')
            && std::all_of(rest.begin(), rest.end(), [](char c) { return word(c | 0x20) || c == '_' || c == '-'; }) && !rest.contains('%');
        if (simple)
            m_generic << digest(selector);
        else if (domains.isEmpty())
            m_complex << QString::fromUtf8(selector);
        else // en todos lados menos en algunos: se guarda con dominio vacío
            m_hide << Hide{0, store(selector), quint16(selector.size()), store(domains), quint16(domains.size())};
        return;
    }
    const quint32 at = store(selector), list = store(domains);
    for (QByteArrayView d : domains.split(','))
        if (d = d.trimmed(); exception ? true : !d.isEmpty() && d[0] != '~')
            (exception ? m_keep : m_hide) << Hide{d.isEmpty() ? 0 : digest(d), at, quint16(selector.size()), list, quint16(std::min<qsizetype>(domains.size(), 65535))};
}

void AdFilter::network(QByteArrayView line)
{
    Rule r;
    const bool exception = line.startsWith("@@");
    if (exception)
        line = line.sliced(2);
    QByteArray domains;
    qsizetype options = line.lastIndexOf('$');
    if (options > 0 && options + 1 < line.size() && (line[options + 1] == '~' || (line[options + 1] >= 'a' && line[options + 1] <= 'z')) && !line.sliced(options).contains('/')) {
        static const QHash<QByteArray, quint16> types{{"script", Script}, {"image", Image}, {"stylesheet", Style}, {"css", Style}, {"xmlhttprequest", Xhr}, {"xhr", Xhr},
            {"subdocument", Frame}, {"frame", Frame}, {"font", Font}, {"media", Media}, {"websocket", Socket}, {"ping", Ping}, {"beacon", Ping}, {"object", Object}, {"other", Other}};
        quint16 only = 0, except = 0;
        for (const QByteArray &raw : line.sliced(options + 1).toByteArray().toLower().split(',')) {
            const bool no = raw.startsWith('~');
            const QByteArray o = no ? raw.mid(1) : raw;
            if (const auto t = types.find(o); t != types.end())
                (no ? except : only) |= *t;
            else if (o == "third-party" || o == "3p")
                r.flags |= no ? First : Third;
            else if (o == "first-party" || o == "1p")
                r.flags |= no ? Third : First;
            else if (o.startsWith("domain=") || o.startsWith("from="))
                domains = o.mid(o.indexOf('=') + 1);
            else if (o == "document" || o == "doc") {
                if (no) continue;
                if (!exception) return; // páginas enteras: eso es cosa del aviso de sitios peligrosos
                r.scope = AllowPage;
            } else if ((o == "elemhide" || o == "ehide") && exception)
                r.scope = KeepElements;
            else if ((o == "generichide" || o == "ghide") && exception)
                r.scope = KeepGeneric;
            else if (o == "important" || o == "match-case" || o == "all" || o == "genericblock")
                continue;
            else
                return; // popup, csp, redirect, removeparam, badfilter...
        }
        r.types = only ? only : quint16(Any & ~except);
        line = line.first(options);
    }
    if (line.size() > 1 && line[0] == '/' && line.endsWith('/'))
        return; // expresiones regulares: pocas y caras
    if (line.startsWith("||")) {
        r.flags |= HostAnchor;
        line = line.sliced(2);
    } else if (line.startsWith('|')) {
        r.flags |= StartAnchor;
        line = line.sliced(1);
    }
    if (line.endsWith('|')) {
        r.flags |= EndAnchor;
        line = line.chopped(1);
    }
    while (line.startsWith('*') && !(r.flags & (HostAnchor | StartAnchor)))
        line = line.sliced(1);
    while (line.endsWith('*') && !(r.flags & EndAnchor))
        line = line.chopped(1);
    // Muy corta y sin límites bloquearía de más.
    if (line.size() < 3 && domains.isEmpty() && r.scope == Request)
        return;
    ++m_count;
    const QByteArray pattern = line.toByteArray().toLower();
    // La forma más común: un dominio entero.
    if (!exception && (r.flags & HostAnchor) && !(r.flags & (First | EndAnchor)) && r.types == Any && domains.isEmpty() && pattern.endsWith('^')) {
        const QByteArrayView host = QByteArrayView(pattern).chopped(1);
        if (host.contains('.') && std::all_of(host.begin(), host.end(), [](char c) { return !separator(c) && c != '%'; })) {
            (r.flags & Third ? m_thirdHosts : m_hosts) << digest(host);
            return;
        }
    }
    r.text = store(pattern);
    r.length = quint16(pattern.size());
    if (!domains.isEmpty()) {
        if (domains.size() > 65535)
            return;
        r.domains = store(domains);
        r.domainsLength = quint16(domains.size());
    }
    if (r.scope != Request)
        m_pages << r;
    else
        (exception ? m_allow : m_block).rules << r;
}

void AdFilter::build(Index &index) const
{
    // Cada regla se anota bajo su palabra menos común; al consultar solo se miran las
    // reglas cuya palabra está en la dirección.
    const auto candidates = [this](const Rule &r) {
        QVector<quint32> out;
        const QByteArrayView t = text(r.text, r.length);
        for (qsizetype i = 0; i < t.size();) {
            if (!word(t[i])) { ++i; continue; }
            qsizetype e = i;
            while (e < t.size() && word(t[e]))
                ++e;
            const bool left = i > 0 ? t[i - 1] != '*' : bool(r.flags & (HostAnchor | StartAnchor));
            const bool right = e < t.size() ? t[e] != '*' : bool(r.flags & EndAnchor);
            if (left && right && e - i >= 2)
                out << quint32(digest(t.sliced(i, e - i)));
            i = e;
        }
        return out;
    };
    QHash<quint32, int> uses;
    for (const Rule &r : std::as_const(index.rules))
        for (const quint32 t : candidates(r))
            ++uses[t];
    static const QSet<quint32> common = [] {
        QSet<quint32> s;
        for (const char *w : {"http", "https", "www", "com", "net", "js", "html", "css", "php", "gif", "png", "jpg"})
            s << quint32(digest(QByteArrayView(w)));
        return s;
    }();
    for (qsizetype i = 0; i < index.rules.size(); ++i) {
        quint32 best = 0;
        int least = INT_MAX;
        for (const quint32 t : candidates(index.rules[i]))
            if (const int n = uses[t] + (common.contains(t) ? 100000 : 0); n < least) {
                least = n;
                best = t;
            }
        if (least == INT_MAX)
            index.loose << quint32(i);
        else
            index.tokens << (quint64(best) << 32 | quint32(i));
    }
    std::sort(index.tokens.begin(), index.tokens.end());
    index.rules.squeeze();
    index.tokens.squeeze();
}

std::shared_ptr<const AdFilter> AdFilter::compile(const QList<QByteArray> &lists)
{
    auto f = std::make_shared<AdFilter>();
    for (const QByteArray &l : lists)
        f->parse(l);
    for (auto *v : {&f->m_hosts, &f->m_thirdHosts, &f->m_generic}) {
        std::sort(v->begin(), v->end());
        v->erase(std::unique(v->begin(), v->end()), v->end());
        v->squeeze();
    }
    const auto byDomain = [](const Hide &a, const Hide &b) { return a.domain < b.domain; };
    std::stable_sort(f->m_hide.begin(), f->m_hide.end(), byDomain);
    std::stable_sort(f->m_keep.begin(), f->m_keep.end(), byDomain);
    f->m_hide.squeeze();
    f->m_keep.squeeze();
    f->m_text.squeeze();
    f->build(f->m_block);
    f->build(f->m_allow);
    return f;
}

qint64 AdFilter::bytes() const
{
    const auto index = [](const Index &i) { return i.rules.capacity() * qint64(sizeof(Rule)) + i.tokens.capacity() * 8 + i.loose.capacity() * 4; };
    return m_text.capacity() + (m_hosts.capacity() + m_thirdHosts.capacity() + m_generic.capacity()) * 8 + index(m_block) + index(m_allow)
        + (m_hide.capacity() + m_keep.capacity()) * qint64(sizeof(Hide)) + m_pages.capacity() * qint64(sizeof(Rule));
}

bool AdFilter::matches(const Rule &r, const QByteArray &url, const QByteArray &host, const QByteArray &page) const
{
    if (r.domainsLength && !allowedOn(text(r.domains, r.domainsLength), page, '|'))
        return false;
    const QByteArrayView p = text(r.text, r.length);
    const char *pb = p.data(), *pe = pb + p.size(), *b = url.constData(), *e = b + url.size();
    const bool toEnd = r.flags & EndAnchor;
    if (r.flags & StartAnchor)
        return glob(pb, pe, b, e, toEnd);
    if (r.flags & HostAnchor) {
        const qsizetype at = url.indexOf(host, url.indexOf("://") + 3);
        if (at < 0)
            return false;
        for (qsizetype i = 0; i < host.size(); ++i)
            if ((i == 0 || host[i - 1] == '.') && glob(pb, pe, b + at + i, e, toEnd))
                return true;
        return false;
    }
    for (const char *s = b; s < e; ++s)
        if ((*pb == *s || *pb == '^' || *pb == '*' || p.isEmpty()) && glob(pb, pe, s, e, toEnd))
            return true;
    return p.isEmpty();
}

bool AdFilter::search(const Index &index, const QByteArray &url, const QByteArray &host, const QByteArray &page, quint16 type, bool third) const
{
    const auto fits = [&](const Rule &r) {
        return (r.types & type) && !((r.flags & Third) && !third) && !((r.flags & First) && third) && matches(r, url, host, page);
    };
    for (const quint32 i : index.loose)
        if (fits(index.rules[i]))
            return true;
    for (qsizetype i = 0; i < url.size();) {
        if (!word(url[i])) { ++i; continue; }
        qsizetype e = i;
        while (e < url.size() && word(url[e]))
            ++e;
        const quint64 token = quint64(quint32(digest(QByteArrayView(url).sliced(i, e - i)))) << 32;
        for (auto it = std::lower_bound(index.tokens.begin(), index.tokens.end(), token); it != index.tokens.end() && (*it >> 32) == (token >> 32); ++it)
            if (fits(index.rules[quint32(*it)]))
                return true;
        i = e;
    }
    return false;
}

bool AdFilter::blocks(const QByteArray &url, const QByteArray &host, const QByteArray &page, quint16 type, bool thirdParty) const
{
    const bool hit = anyParent(host, [&](QByteArrayView h) {
        const quint64 d = digest(h);
        return has(m_hosts, d) || (thirdParty && has(m_thirdHosts, d));
    }) || search(m_block, url, host, page, type, thirdParty);
    return hit && !search(m_allow, url, host, page, type, thirdParty);
}

AdFilter::Page AdFilter::page(const QByteArray &url, const QByteArray &host) const
{
    Page p;
    for (const Rule &r : m_pages) {
        bool &flag = r.scope == AllowPage ? p.allow : r.scope == KeepElements ? p.keepElements : p.keepGeneric;
        flag = flag || matches(r, url, host, host);
    }
    return p;
}

QStringList AdFilter::excepted(const QByteArray &host) const
{
    QStringList out;
    const auto add = [&](quint64 domain) {
        for (auto it = std::lower_bound(m_keep.begin(), m_keep.end(), domain, [](const Hide &h, quint64 d) { return h.domain < d; }); it != m_keep.end() && it->domain == domain; ++it)
            out << QString::fromUtf8(text(it->text, it->length));
    };
    add(0);
    anyParent(host, [&](QByteArrayView h) { add(digest(h)); return false; });
    return out;
}

QStringList AdFilter::selectors(const QByteArray &host, const Page &page) const
{
    if (page.allow || page.keepElements)
        return {};
    QStringList out = page.keepGeneric ? QStringList() : m_complex;
    const auto add = [&](quint64 domain) {
        for (auto it = std::lower_bound(m_hide.begin(), m_hide.end(), domain, [](const Hide &h, quint64 d) { return h.domain < d; }); it != m_hide.end() && it->domain == domain; ++it)
            if (allowedOn(text(it->domains, it->domainsLength), host, ','))
                out << QString::fromUtf8(text(it->text, it->length));
    };
    if (!page.keepGeneric)
        add(0);
    anyParent(host, [&](QByteArrayView h) { add(digest(h)); return false; });
    const QStringList keep = excepted(host);
    if (!keep.isEmpty())
        out.removeIf([&](const QString &s) { return keep.contains(s); });
    return out;
}

QStringList AdFilter::present(const QStringList &names, const QByteArray &host, const Page &page) const
{
    if (page.allow || page.keepElements || page.keepGeneric)
        return {};
    QStringList out;
    for (const QString &n : names)
        if (has(m_generic, digest(n.toUtf8())))
            out << n;
    if (!out.isEmpty())
        for (const QString &k : excepted(host))
            out.removeAll(k);
    return out;
}
