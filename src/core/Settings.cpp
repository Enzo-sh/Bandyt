#include "Settings.h"

const QVariantMap &Settings::defaults()
{
    static const QVariantMap d{
        // Apariencia
        {"theme", "system"},            // system | dark | light
        {"accent", "#1F7DFF"},
        {"tabLayout", "top"},           // top | side
        {"sideTabsSlim", false},        // lateral plegada: solo iconos
        {"sideTabsWidth", 232},
        {"showBookmarksBar", false},
        {"showHomeButton", true},
        {"systemFrame", false},
        {"windowButtons", "right"},     // left | right
        {"macButtons", true},           // círculos de color
        {"translucentTabs", true},
        {"reduceMotion", false},
        {"compact", false},
        // Inicio
        {"startup", "restore"},         // restore | start | custom
        {"homePage", "bandyt:inicio"},
        {"startupPage", ""},
        {"startBackground", "brand"}, // brand | plain | image
        {"startImage", ""},
        {"startClock", true},
        {"startTiles", true},
        // Búsqueda
        {"searchEngine", "duckduckgo"},
        {"customSearch", ""},
        {"mailService", "gmail"},       // dónde se escriben los mailto: gmail | outlook | yahoo
        {"assistant", true},            // Quickzap
        {"searchAnswers", "auto"},      // respuesta sobre los resultados: auto, click, off
        // Rendimiento
        {"suspendTabs", true},
        {"freezeAfterSec", 20},
        {"discardAfterMin", 10},
        {"yieldMode", "auto"},          // con otro programa adelante: auto | always | never
        {"suspendExceptions", QStringList{}},
        {"sharedProcesses", true},      // un proceso por sitio
        {"hardwareAcceleration", true},
        {"graphicsMode", "auto"},       // auto | performance | compatible
        {"cacheLimitMb", 150},
        {"smoothScrolling", true},
        {"preloadLinks", true},         // pedir la página del enlace y despertar la pestaña bajo el puntero
        // Seguridad
        {"safeBrowsing", true},
        {"httpsFirst", true},
        {"httpExceptions", QStringList{}},
        {"warnDownloads", true},
        {"siteIsolation", true},
        {"secureDns", "system"},        // system | cloudflare | quad9 | google
        // Privacidad
        {"blockTrackers", true},
        {"filterExceptions", QStringList{}},
        {"blockLists", QStringList{"anuncios", "rastreo", "espanol"}},
        {"hideAds", true},              // ocultar los huecos y anuncios propios del sitio
        {"ownFilters", ""},             // reglas propias, sintaxis de Adblock Plus
        // Traducción
        {"phoneAssistant", true},       // Quickzap contesta a los teléfonos vinculados
        {"syncTabs", true},             // mostrar las pestañas de esta PC en el teléfono
        {"readerStyle", ""},            // JSON: tamaño, ancho, tono y letra del modo lectura
        {"translateOffer", true},
        {"translateTo", ""},            // vacío: el idioma del sistema
        {"translateAlways", QStringList{}},
        {"thirdPartyCookies", true},
        {"rememberHistory", true},
        {"indexPages", true},           // texto de las páginas, para buscar por contenido
        {"indexExceptions", QStringList{}},
        // Contraseñas y actualizaciones
        {"savePasswords", true},
        {"autofillPasswords", true},
        {"autoUpdate", true},
        // Permisos por defecto: ask | block
        {"permCamera", "ask"},
        {"permMicrophone", "ask"},
        {"permLocation", "ask"},
        {"permNotifications", "ask"},
        {"permClipboard", "ask"},
        {"permScreen", "ask"},
        // Descargas
        {"downloadDir", ""},
        {"askDownload", false},
        // Ventana
        {"windowWidth", 1280},
        {"windowHeight", 820},
        {"windowMaximized", false},
    };
    return d;
}

static QVariant coerce(const QVariant &value, const QVariant &reference)
{
    QVariant v = value;
    return v.convert(reference.metaType()) ? v : reference;
}

Settings::Settings(const QString &filePath, QObject *parent)
    : QQmlPropertyMap(this, parent), m_store(filePath, QSettings::IniFormat)
{
    const auto &d = defaults();
    for (auto it = d.begin(); it != d.end(); ++it)
        insert(it.key(), m_store.contains(it.key()) ? coerce(m_store.value(it.key()), it.value())
                                                    : it.value());
}

QVariant Settings::updateValue(const QString &key, const QVariant &input)
{
    // Escritura desde QML: se normaliza al tipo del valor por defecto y se guarda.
    if (!defaults().contains(key))
        return value(key);
    const QVariant v = coerce(input, defaults().value(key));
    persist(key, v);
    QMetaObject::invokeMethod(this, [this, key, v] { emit changed(key, v); }, Qt::QueuedConnection);
    return v;
}

void Settings::set(const QString &key, const QVariant &input)
{
    if (!defaults().contains(key))
        return;
    const QVariant v = coerce(input, defaults().value(key));
    if (v == value(key))
        return;
    insert(key, v);
    persist(key, v);
    emit changed(key, v);
}

QVariant Settings::defaultFor(const QString &key) const { return defaults().value(key); }

void Settings::resetAll()
{
    for (auto it = defaults().begin(); it != defaults().end(); ++it)
        set(it.key(), it.value());
}

void Settings::persist(const QString &key, const QVariant &value)
{
    if (value == defaults().value(key))
        m_store.remove(key);
    else
        m_store.setValue(key, value);
}
