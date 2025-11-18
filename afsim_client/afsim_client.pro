QT += core gui widgets
CONFIG += c++17 console
CONFIG -= app_bundle
TEMPLATE = app

DEFINES += QT_DEPRECATED_WARNINGS

INCLUDEPATH += include

SOURCES += \
    src/main.cpp \
    src/MainWindow.cpp \
    src/PlatformResource.cpp \
    src/NodePaletteWidget.cpp \
    src/GraphScene.cpp \
    src/ScriptGenerator.cpp

HEADERS += \
    include/afsim_client/MainWindow.hpp \
    include/afsim_client/PlatformResource.hpp \
    include/afsim_client/NodePaletteWidget.hpp \
    include/afsim_client/GraphScene.hpp \
    include/afsim_client/ScriptGenerator.hpp

RESOURCES += resources/afsim_client.qrc
