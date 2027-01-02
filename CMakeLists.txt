cmake_minimum_required(VERSION 3.22)
project(Bandyt VERSION 2.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()
option(BANDYT_TESTS "Compilar las pruebas unitarias" ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core CorePrivate Gui Qml Quick QuickControls2 Network Sql Svg WebEngineCore WebEngineQuick WebChannelQuick)
find_package(OpenSSL 3 REQUIRED COMPONENTS Crypto)
if(UNIX)
    find_package(Qt6 REQUIRED COMPONENTS DBus)
endif()
qt_standard_project_setup(REQUIRES 6.8)
if(MSVC)
    add_compile_options(/W3 /utf-8 /permissive-)
    add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
else()
    add_compile_options(-Wall -Wextra)
endif()

# Núcleo: datos y reglas. Sin dependencia del motor web ni de la interfaz.
qt_add_library(bandyt_core STATIC
    src/core/Settings.cpp src/core/Settings.h
    src/core/Database.cpp src/core/Database.h
    src/core/UrlTools.cpp src/core/UrlTools.h
    src/core/HistoryStore.cpp src/core/HistoryStore.h
    src/core/BookmarkModel.cpp src/core/BookmarkModel.h
    src/core/TileModel.cpp src/core/TileModel.h
    src/core/SuggestionModel.cpp src/core/SuggestionModel.h
    src/core/TabModel.cpp src/core/TabModel.h
    src/core/SessionStore.cpp src/core/SessionStore.h
    src/core/Importer.cpp src/core/Importer.h
    src/core/Vault.cpp src/core/Vault.h)
target_include_directories(bandyt_core PUBLIC src/core)

qt_add_library(bandyt_sync STATIC
    src/sync/QrCode.cpp src/sync/QrCode.h
    src/sync/Sync.cpp src/sync/Sync.h)
target_include_directories(bandyt_sync PUBLIC src/sync)
target_link_libraries(bandyt_sync PUBLIC bandyt_core Qt6::Network)
target_link_libraries(bandyt_core PUBLIC Qt6::Core Qt6::Qml Qt6::Network Qt6::Sql PRIVATE OpenSSL::Crypto)

# Sistema operativo.
qt_add_library(bandyt_platform STATIC
    src/platform/DefaultApps.cpp src/platform/DefaultApps.h
    src/platform/ProcessStats.cpp src/platform/ProcessStats.h
    src/platform/Background.cpp src/platform/Background.h
    src/platform/SystemIntegration.cpp src/platform/SystemIntegration.h
    src/platform/KeyStore.cpp src/platform/KeyStore.h
    src/platform/Updater.cpp src/platform/Updater.h
    src/platform/Speaker.cpp src/platform/Speaker.h
    src/platform/Graphics.cpp src/platform/Graphics.h
    src/platform/Backdrop.cpp src/platform/Backdrop.h)
target_include_directories(bandyt_platform PUBLIC src/platform)
target_link_libraries(bandyt_platform PUBLIC Qt6::Gui Qt6::Quick)
if(WIN32)
    target_link_libraries(bandyt_platform PRIVATE psapi crypt32 ole32 sapi)
else()
    target_link_libraries(bandyt_platform PRIVATE Qt6::DBus)
endif()

# Motor web: lo único en C++ que conoce a Qt WebEngine.
qt_add_library(bandyt_engine STATIC
    src/engine/Engine.cpp src/engine/Engine.h
    src/engine/AdFilter.cpp src/engine/AdFilter.h
    src/engine/AdBlocker.cpp src/engine/AdBlocker.h
    src/engine/Translator.cpp src/engine/Translator.h
    src/engine/RequestFilter.cpp src/engine/RequestFilter.h
    src/engine/PermissionStore.cpp src/engine/PermissionStore.h
    src/engine/DownloadManager.cpp src/engine/DownloadManager.h
    src/engine/ExtensionStore.cpp src/engine/ExtensionStore.h
    src/engine/ThreatList.cpp src/engine/ThreatList.h)
target_include_directories(bandyt_engine PUBLIC src/engine)
target_link_libraries(bandyt_engine PUBLIC bandyt_core bandyt_platform Qt6::WebEngineCore Qt6::WebEngineQuick PRIVATE Qt6::CorePrivate)

# Quickzap, la IA local del usuario.
qt_add_library(bandyt_assistant STATIC src/assistant/Assistant.cpp src/assistant/Assistant.h)
target_include_directories(bandyt_assistant PUBLIC src/assistant)
target_link_libraries(bandyt_assistant PUBLIC Qt6::Gui Qt6::Network Qt6::Qml)

qt_add_executable(bandyt WIN32
    src/app/main.cpp
    src/app/SingleInstance.cpp src/app/SingleInstance.h
    src/app/IconProvider.cpp src/app/IconProvider.h)
target_compile_definitions(bandyt PRIVATE BANDYT_VERSION="${PROJECT_VERSION}")
target_link_libraries(bandyt PRIVATE bandyt_core bandyt_sync bandyt_platform bandyt_engine bandyt_assistant
    Qt6::Quick Qt6::QuickControls2 Qt6::Svg Qt6::WebChannelQuick)

file(GLOB_RECURSE BANDYT_QML RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS ui/*.qml)
set_source_files_properties(ui/theme/Theme.qml ui/controls/MenuState.qml ui/engine/PageScripts.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
qt_add_qml_module(bandyt URI Bandyt.Ui VERSION 1.0 RESOURCE_PREFIX /qt/qml NO_PLUGIN QML_FILES ${BANDYT_QML})

file(GLOB BANDYT_ASSETS RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}/assets CONFIGURE_DEPENDS
    assets/icons/*.svg assets/logo/*.svg assets/art/*.svg assets/fonts/*.ttf assets/filters/*.txt assets/scripts/*.js assets/traductor/* assets/sync/*)
list(TRANSFORM BANDYT_ASSETS PREPEND assets/ OUTPUT_VARIABLE BANDYT_ASSET_FILES)
qt_add_resources(bandyt "assets" PREFIX "/bandyt" BASE assets FILES ${BANDYT_ASSET_FILES})

if(WIN32)
    set_target_properties(bandyt PROPERTIES OUTPUT_NAME Bandyt)
    configure_file(instaladores/windows/bandyt.rc.in ${CMAKE_CURRENT_BINARY_DIR}/bandyt.rc @ONLY)
    target_sources(bandyt PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/bandyt.rc)
endif()
if(UNIX AND NOT APPLE)
    # El ejecutable vive en motor/bin, junto a las bibliotecas en motor/lib.
    set_target_properties(bandyt PROPERTIES INSTALL_RPATH "$ORIGIN/../lib")
endif()
install(TARGETS bandyt RUNTIME DESTINATION bin)

if(BANDYT_TESTS)
    enable_testing()
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(bandyt_tests tests/unit/tst_core.cpp)
    target_link_libraries(bandyt_tests PRIVATE bandyt_sync bandyt_core bandyt_platform bandyt_engine bandyt_assistant Qt6::Test)
    add_test(NAME core COMMAND bandyt_tests)
    set_tests_properties(core PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
