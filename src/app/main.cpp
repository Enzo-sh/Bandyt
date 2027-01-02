#include "Assistant.h"
#include "Backdrop.h"
#include "Background.h"
#include "BookmarkModel.h"
#include "Database.h"
#include "DownloadManager.h"
#include "Engine.h"
#include "HistoryStore.h"
#include "IconProvider.h"
#include "PermissionStore.h"
#include "ProcessStats.h"
#include "RequestFilter.h"
#include "SessionStore.h"
#include "Settings.h"
#include "SingleInstance.h"
#include "SuggestionModel.h"
#include "Speaker.h"
#include "SystemIntegration.h"
#include "TabModel.h"
#include "TileModel.h"
#include "UrlTools.h"
#include "Graphics.h"
#include "KeyStore.h"
#include "Updater.h"
#include "Sync.h"
#include "Vault.h"
#include <QCommandLineParser>
#include <QDir>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWebEngineProfile>
#include <QStandardPaths>
#include <QtWebEngineQuick/qtwebenginequickglobal.h>
#include <cstdio>
#ifdef __GLIBC__
#include <malloc.h>
#endif

// Estas opciones hacen falta antes de que exista QGuiApplication.
static QString earlyOption(int argc, char **argv, const QByteArray &name)
{
    for (int i = 1; i < argc; ++i) {
        const QByteArray a(argv[i]);
        if (a == name && i + 1 < argc)
            return QFile::decodeName(argv[i + 1]);
        if (a.startsWith(name + '='))
            return QFile::decodeName(a.mid(name.size() + 1));
    }
    return {};
}

int main(int argc, char *argv[])
{
#ifdef __GLIBC__
    // Menos reservas paralelas, y los bloques grandes vuelven al sistema apenas se sueltan.
    mallopt(M_ARENA_MAX, 4);
    mallopt(M_MMAP_THRESHOLD, 256 * 1024);
    mallopt(M_TRIM_THRESHOLD, 512 * 1024);
#endif
    QCoreApplication::setApplicationName("Bandyt");
    QCoreApplication::setApplicationVersion(BANDYT_VERSION);
    QGuiApplication::setDesktopFileName("bandyt");

    QString dataDir = earlyOption(argc, argv, "--data-dir");
    QString cacheDir;
    if (dataDir.isEmpty()) {
        dataDir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/bandyt";
        cacheDir = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + "/bandyt";
    } else {
        dataDir = QDir(dataDir).absolutePath();
        cacheDir = dataDir + "/cache";
    }
    QDir().mkpath(dataDir);
    QFile::setPermissions(dataDir, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);

    Settings settings(dataDir + "/preferencias.ini");
    Graphics graphics(settings.get("graphicsMode").toString(), settings.get("hardwareAcceleration").toBool(), dataDir);
    Engine::configureBeforeStart(settings, graphics.flags(), graphics.features());
    QtWebEngineQuick::initialize();
    QQuickStyle::setStyle("Basic");
    QGuiApplication app(argc, argv);

    QCommandLineParser parser;
    parser.setApplicationDescription("Bandyt, navegador web liviano");
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption({"private", "Abre una ventana privada."});
    parser.addOption({"new-window", "Abre una ventana nueva."});
    parser.addOption({"data-dir", "Carpeta de datos alternativa.", "carpeta"});
    parser.addOption({"autoprueba", "Comprueba el motor web y termina."});
    parser.addPositionalArgument("direcciones", "Páginas para abrir.", "[direcciones...]");
    parser.process(app);

    QStringList message{parser.isSet("private") ? "private" : parser.isSet("new-window") ? "window" : "tab"};
    for (const QString &a : parser.positionalArguments()) {
        const QFileInfo file(a);
        message << (file.exists() ? QUrl::fromLocalFile(file.absoluteFilePath()).toString() : a);
    }
    SingleInstance instance(dataDir);
    if (instance.forward(message))
        return 0;
    instance.listen();

    // Antes de que el motor cree sus procesos, para que queden todos en el mismo grupo.
    Background background;
    background.claimOwnGroup();

    for (const char *f : {"Onest_400Regular", "Onest_500Medium", "Onest_600SemiBold"})
        QFontDatabase::addApplicationFont(QString(":/bandyt/fonts/%1.ttf").arg(f));
    QFont font("Onest");
    font.setPixelSize(13);
    app.setFont(font);
    app.setWindowIcon(QIcon(":/bandyt/logo/app-icon.svg"));
    app.setQuitOnLastWindowClosed(true);

    // Núcleo: no conoce ni al motor ni a la interfaz.
    Database db(dataDir + "/bandyt.db");
    UrlTools urls(&settings);
    HistoryStore history(&db);
    BookmarkStore bookmarks(&db);
    TileModel tiles(&db, &history);
    SessionStore session(dataDir + "/sesion.json");
    HistoryModel::setStore(&history);
    BookmarkModel::setStore(&bookmarks);
    SuggestionModel::setSources(&db, &urls);

    Importer importer(&bookmarks, &history);
    Sync sync(dataDir + "/sincronizacion.json", &bookmarks, [&] { return settings.get("syncTabs").toBool() ? session.openTabs() : QJsonArray(); });

    Vault vault(&db, [dataDir](QString *error) { return KeyStore::masterKey(dataDir, error); }, dataDir + "/clave-maestra.json");
    VaultModel::setVault(&vault);
    auto assistant = std::make_unique<Assistant>(dataDir);
    AssistantChat::setAssistant(assistant.get());
    sync.setAsk([&](const QJsonObject &question, const Sync::Part &part) -> QObject * {
        if (settings.get("assistant").toBool() && settings.get("phoneAssistant").toBool() && assistant->available())
            return assistant->relay(question, part);
        part({{"type", "error"}, {"message", "Quickzap está desactivada para los teléfonos en esta PC."}, {"fin", true}});
        return nullptr;
    });
    ProcessStats stats;
    Updater updater;
    updater.schedule(settings.get("autoUpdate").toBool());
    QObject::connect(&settings, &Settings::changed, &updater, [&](const QString &key, const QVariant &v) {
        if (key == "autoUpdate")
            updater.schedule(v.toBool());
    });
    Wallpaper::setCacheDir(cacheDir);
    SystemIntegration system;
    system.refreshMenuEntry();
    Speaker speaker;
    PermissionStore permissions(&db, &settings);
    DownloadManager downloads(&db, &settings);
    auto engine = std::make_unique<Engine>(Engine::Parts{&settings, &downloads, &permissions, &stats}, dataDir, cacheDir);

    const char *uri = "Bandyt.Core";
    qmlRegisterSingletonInstance(uri, 1, 0, "Settings", &settings);
    qmlRegisterSingletonInstance(uri, 1, 0, "Urls", &urls);
    qmlRegisterSingletonInstance(uri, 1, 0, "History", &history);
    qmlRegisterSingletonInstance(uri, 1, 0, "Bookmarks", &bookmarks);
    qmlRegisterSingletonInstance(uri, 1, 0, "Importer", &importer);
    qmlRegisterSingletonInstance(uri, 1, 0, "Sync", &sync);
    qmlRegisterSingletonInstance(uri, 1, 0, "Tiles", &tiles);
    qmlRegisterSingletonInstance(uri, 1, 0, "Session", &session);
    qmlRegisterSingletonInstance(uri, 1, 0, "Stats", &stats);
    qmlRegisterSingletonInstance(uri, 1, 0, "Background", &background);
    qmlRegisterSingletonInstance(uri, 1, 0, "System", &system);
    qmlRegisterSingletonInstance(uri, 1, 0, "Speaker", &speaker);
    qmlRegisterSingletonInstance(uri, 1, 0, "Permissions", &permissions);
    qmlRegisterSingletonInstance(uri, 1, 0, "Downloads", &downloads);
    qmlRegisterSingletonInstance(uri, 1, 0, "Engine", engine.get());
    qmlRegisterSingletonInstance(uri, 1, 0, "Vault", &vault);
    qmlRegisterSingletonInstance(uri, 1, 0, "Graphics", &graphics);
    qmlRegisterUncreatableType<AdBlocker>(uri, 1, 0, "AdBlocker", "Pertenece a Engine");
    qmlRegisterUncreatableType<Translator>(uri, 1, 0, "Translator", "Pertenece a Engine");
    qmlRegisterUncreatableType<ThreatList>(uri, 1, 0, "ThreatList", "Pertenece a Engine");
    qmlRegisterSingletonInstance(uri, 1, 0, "Updater", &updater);
    qmlRegisterType<VaultModel>(uri, 1, 0, "VaultModel");
    qmlRegisterUncreatableType<ExtensionStore>(uri, 1, 0, "ExtensionStore", "Pertenece a Engine");
    qmlRegisterSingletonInstance(uri, 1, 0, "Assistant", assistant.get());
    qmlRegisterType<AssistantChat>(uri, 1, 0, "AssistantChat");
    qmlRegisterType<Backdrop>(uri, 1, 0, "Backdrop");
    qmlRegisterType<TabModel>(uri, 1, 0, "TabModel");
    qmlRegisterType<HistoryModel>(uri, 1, 0, "HistoryModel");
    qmlRegisterType<BookmarkModel>(uri, 1, 0, "BookmarkModel");
    qmlRegisterType<SuggestionModel>(uri, 1, 0, "SuggestionModel");
    qmlRegisterUncreatableType<RequestFilter>(uri, 1, 0, "RequestFilter", "Pertenece a Engine");

    int code = 0;
    if (parser.isSet("autoprueba")) {
        // Verifica el motor: carga una página real y sale con 0 si respondió.
        QQmlApplicationEngine qml;
        qml.loadFromModule("Bandyt.Ui", "SelfTest");
        return qml.rootObjects().isEmpty() ? 1 : app.exec();
    }
    {
        QQmlApplicationEngine qml;
        qml.addImageProvider("icon", new IconProvider);
        qml.setInitialProperties({{"launchMode", message.first()}, {"launchUrls", message.mid(1)}});
        qml.loadFromModule("Bandyt.Ui", "App");
        if (qml.rootObjects().isEmpty())
            return 1;
        QObject *root = qml.rootObjects().first();
        graphics.watchStart();
        QObject::connect(&instance, &SingleInstance::received, root, [root](const QStringList &m) {
            QMetaObject::invokeMethod(root, "handleLaunch", Q_ARG(QVariant, m.first()), Q_ARG(QVariant, m.mid(1)));
        });
        code = app.exec();
        session.finish();
        downloads.cancelAll();
    } // las vistas mueren antes que los perfiles
    engine.reset();
    settings.sync();
    graphics.cleanExit();
    return code;
}
