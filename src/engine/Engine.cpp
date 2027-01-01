#include "Engine.h"
#include "DownloadManager.h"
#include "PermissionStore.h"
#include "ProcessStats.h"
#include "RequestFilter.h"
#include "Settings.h"
#include "TabModel.h"
#include <QFile>
#include <QLocale>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWebEngineDownloadRequest>
#include <QQuickWebEngineProfile>
#include <QRegularExpression>
#include <QWebEngineCookieStore>
#include <QWebEngineExtensionManager>
#include <QWebEngineGlobalSettings>
#include <QWebEngineNotification>
#include <QtWebEngineCore/qtwebenginecoreversion.h>
#include <QtWebEngineCore/qtwebenginecoreglobal.h>

void Engine::configureBeforeStart(const Settings &s, const QStringList &graphicsFlags, const QStringList &graphicsFeatures)
{
    // Se respeta lo que el usuario ya haya puesto en la variable de entorno.
    QByteArrayList flags{qgetenv("QTWEBENGINE_CHROMIUM_FLAGS")};
    if (s.get("sharedProcesses").toBool())
        flags << "--process-per-site";
    // Cada sitio en su proceso, también dentro de los marcos: una página no puede
    // leer la memoria de otra aunque falle el motor.
    if (s.get("siteIsolation").toBool())
        flags << "--site-per-process";
    for (const QString &f : graphicsFlags)
        flags << f.toLatin1();
    if (!graphicsFeatures.isEmpty())
        flags << "--enable-features=" + graphicsFeatures.join(',').toLatin1();
    // Servicios de Chromium que un navegador sin cuenta de Google no usa.
    flags << "--disable-features=SpareRendererForSitePerProcess,MediaRouter,OptimizationHints,Translate,InterestFeedContentSuggestions";
    flags << "--disable-background-networking" << "--disable-component-update" << "--disable-domain-reliability"
          << "--no-pings";
    qputenv("QTWEBENGINE_CHROMIUM_FLAGS", flags.join(' ').trimmed());
    Translator::registerScheme();
}

// La carpeta se fija al crear el perfil. Cambiarla después reemplaza las preferencias
// internas del motor y lo hace caer al activar una extensión (qutebrowser y otros
// proyectos informaron lo mismo en Qt 6.10 y 6.11).
QQuickWebEngineProfile *Engine::createProfile(const QString &storage, const QString &cache)
{
    auto *factory = new QQmlEngine(this);
    QQmlComponent component(factory);
    component.setData("import QtWebEngine\nWebEngineProfilePrototype {\n"
                      " storageName: 'bandyt'; httpCacheType: WebEngineProfile.DiskHttpCache\n"
                      " persistentCookiesPolicy: WebEngineProfile.AllowPersistentCookies\n"
                      " persistentPermissionsPolicy: WebEngineProfile.PersistentPermissionsPolicy.StoreOnDisk }", {});
    QObject *prototype = component.createWithInitialProperties({{"persistentStoragePath", storage}, {"cachePath", cache}});
    QQuickWebEngineProfile *profile = nullptr;
    if (prototype) {
        prototype->setParent(factory);
        QMetaObject::invokeMethod(prototype, "instance", Q_RETURN_ARG(QQuickWebEngineProfile *, profile));
    }
    if (!profile)
        qFatal("No se pudo crear el perfil: %s", qPrintable(component.errorString()));
    QQmlEngine::setObjectOwnership(profile, QQmlEngine::CppOwnership);
    return profile;
}

Engine::Engine(const Parts &parts, const QString &dataDir, const QString &cacheDir, QObject *parent)
    : QObject(parent), m_p(parts), m_profile(createProfile(dataDir + "/web", cacheDir + "/web")),
      m_ads(new AdBlocker(dataDir, ":/bandyt/filters/rastreadores.txt", this)), m_filter(new RequestFilter(m_ads, this))
{
    m_threats = new ThreatList(dataDir, this);
    m_translator = new Translator(dataDir, this);
    m_filter->setThreats(m_threats);
    setup(m_profile, false);
    m_extensions = new ExtensionStore(m_profile->extensionManager(), cacheDir, dataDir + "/extensiones-apagadas.json", this);
    m_p.permissions->setProfile(m_profile);
    for (const char *key : {"autoUpdate", "safeBrowsing", "secureDns", "filterExceptions", "hideAds", "blockLists", "ownFilters", "blockTrackers", "cacheLimitMb"})
        applySetting(key);
    connect(m_p.settings, &Settings::changed, this, &Engine::applySetting);
}

Engine::~Engine() { delete m_private; }

void Engine::setup(QQuickWebEngineProfile *p, bool isPrivate)
{
    // Identificación de Chrome estándar: muchos sitios rechazan agentes desconocidos.
    // La excepción es el acceso a Google, que compara esa identificación con otras
    // señales del motor y rechaza a quien dice ser Chrome sin serlo: ahí va la real.
    if (m_realAgent.isEmpty()) {
        m_realAgent = p->httpUserAgent();
        m_filter->setRealAgent(m_realAgent.toUtf8());
    }
    static const QRegularExpression extra("\\s*(QtWebEngine|Bandyt)/\\S+");
    p->setHttpUserAgent(p->httpUserAgent().remove(extra));
    const QStringList langs = QLocale::system().uiLanguages();
    QStringList accept;
    for (const QString &l : langs)
        if (l != "C" && l.size() <= 5 && !accept.contains(l))
            accept << l;
    if (accept.isEmpty())
        accept << "es";
    p->setHttpAcceptLanguage(accept.mid(0, 4).join(','));
    p->setUrlRequestInterceptor(m_filter);
    p->cookieStore()->setCookieFilter([s = m_p.settings](const QWebEngineCookieStore::FilterRequest &r) {
        return !r.thirdParty || s->get("thirdPartyCookies").toBool();
    });
    connect(p, &QQuickWebEngineProfile::downloadRequested, this, [this, isPrivate](QQuickWebEngineDownloadRequest *d) {
        m_p.downloads->take(d, isPrivate);
    });
    connect(p, &QQuickWebEngineProfile::presentNotification, this, [this](QWebEngineNotification *n) {
        n->show();
        emit notificationArrived({{"title", n->title()}, {"message", n->message()}, {"origin", n->origin().host()},
                                  {"source", QVariant::fromValue<QObject *>(n)}});
    });
    connect(p, &QQuickWebEngineProfile::clearHttpCacheCompleted, this, &Engine::cacheCleared);
}

void Engine::applySetting(const QString &key)
{
    if (key == "autoUpdate")
        m_extensions->schedule(m_p.settings->get(key).toBool());
    else if (key == "safeBrowsing")
        m_threats->setEnabled(m_p.settings->get(key).toBool());
    else if (key == "secureDns") {
        static const QMap<QString, QString> servers{{"cloudflare", "https://cloudflare-dns.com/dns-query"},
                                                    {"quad9", "https://dns.quad9.net/dns-query"},
                                                    {"google", "https://dns.google/dns-query"}};
        const QString server = servers.value(m_p.settings->get(key).toString());
        QWebEngineGlobalSettings::DnsMode mode;
        if (!server.isEmpty()) {
            mode.secureMode = QWebEngineGlobalSettings::SecureDnsMode::SecureWithFallback;
            mode.serverTemplates = {server};
        }
        QWebEngineGlobalSettings::setDnsMode(mode);
    } else if (key == "blockTrackers")
        m_ads->setEnabled(m_p.settings->get(key).toBool());
    else if (key == "filterExceptions")
        m_ads->setExceptions(m_p.settings->get(key).toStringList());
    else if (key == "hideAds")
        m_ads->setHiding(m_p.settings->get(key).toBool());
    else if (key == "blockLists")
        m_ads->setLists(m_p.settings->get(key).toStringList());
    else if (key == "ownFilters")
        m_ads->setOwnRules(m_p.settings->get(key).toString());
    else if (key == "cacheLimitMb")
        m_profile->setHttpCacheMaximumSize(m_p.settings->get(key).toInt() * 1024 * 1024);
}

QQuickWebEngineProfile *Engine::acquirePrivate()
{
    if (!m_private) {
        m_private = new QQuickWebEngineProfile();
        m_private->setOffTheRecord(true);
        m_private->setPersistentPermissionsPolicy(QQuickWebEngineProfile::PersistentPermissionsPolicy::StoreInMemory);
        setup(m_private, true);
        QQmlEngine::setObjectOwnership(m_private, QQmlEngine::CppOwnership);
    }
    ++m_privateUsers;
    return m_private;
}

void Engine::releasePrivate()
{
    if (--m_privateUsers <= 0 && m_private) {
        m_privateUsers = 0;
        m_private->deleteLater();
        m_private.clear();
    }
}

void Engine::clearCookies() { m_profile->cookieStore()->deleteAllCookies(); }
void Engine::clearCache() { m_profile->clearHttpCache(); }

void Engine::setExcepted(const QString &host, bool excepted)
{
    // Al quitarla se saca también la de un dominio superior, que alcanza a este.
    QStringList list = m_p.settings->get("filterExceptions").toStringList();
    list.removeIf([&](const QString &e) { return host == e || host.endsWith('.' + e); });
    if (excepted && !host.isEmpty())
        list << host;
    m_p.settings->set("filterExceptions", list);
}

QVariantList Engine::planSuspension(TabModel *tabs, int level) const
{
    SuspendRules r;
    r.enabled = m_p.settings->get("suspendTabs").toBool();
    r.freezeAfterMs = m_p.settings->get("freezeAfterSec").toLongLong() * 1000;
    r.discardAfterMs = m_p.settings->get("discardAfterMin").toLongLong() * 60'000;
    r.exceptions = m_p.settings->get("suspendExceptions").toStringList();
    if (level > 0) // se usa otro programa: lo que no se ve se detiene ya
        r.freezeAfterMs = 0;
    if (level > 1) // y además hace falta la memoria
        r.discardAfterMs = std::min<qint64>(r.discardAfterMs, 60'000);
    r.memoryPressure = r.enabled && m_p.stats->underPressure();
    QVariantList out;
    for (const auto &a : tabs->planSuspension(TabModel::clockMs(), r))
        out << QVariantMap{{"id", a.id}, {"life", int(a.target)}};
    return out;
}

QString Engine::script(const QString &name) const
{
    QFile f(":/bandyt/scripts/" + name + ".js");
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

QString Engine::chromiumVersion() const { return qWebEngineChromiumVersion(); }
QString Engine::engineVersion() const { return qWebEngineVersion(); }
