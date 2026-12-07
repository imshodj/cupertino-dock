TEMPLATE = app
TARGET = cupertino-dock
QT += core gui widgets qml quick quickcontrols2 dbus concurrent
CONFIG += c++20 release
DEFINES += QT_NO_KEYWORDS
OBJECTS_DIR = build
MOC_DIR = build
RCC_DIR = build

KF = /usr/include/KF6
INCLUDEPATH += /usr/include/LayerShellQt /usr/include/taskmanager \
    $$KF/KWindowSystem $$KF/KService $$KF/KIOCore $$KF/KIOGui $$KF/KIOWidgets \
    $$KF/KCoreAddons $$KF/KConfig $$KF/KConfigCore $$KF/KIO $$KF/KJobWidgets $$KF
LIBS += -lLayerShellQtInterface -ltaskmanager -lKF6WindowSystem -lKF6Service \
    -lKF6KIOCore -lKF6KIOGui -lKF6KIOWidgets -lKF6CoreAddons -lKF6ConfigCore -lwayland-client

HEADERS += src/config.h src/dockmodel.h src/backend.h src/badges.h src/thumbnails.h src/foldermodel.h src/iconprovider.h src/outputorder.h
SOURCES += src/main.cpp src/config.cpp src/dockmodel.cpp src/backend.cpp src/badges.cpp src/thumbnails.cpp src/foldermodel.cpp src/outputorder.cpp
RESOURCES += resources.qrc

# Compile the glass shader for every RHI backend (OpenGL, GLES, Vulkan).
qsb.target = shaders/glass.frag.qsb
qsb.depends = shaders/glass.frag
qsb.commands = $$[QT_HOST_BINS]/qsb --glsl '100es,120,150,300es' -o shaders/glass.frag.qsb shaders/glass.frag
QMAKE_EXTRA_TARGETS += qsb

# Wayland protocol glue for KDE's display priority.
ORDER_XML = $$PWD/src/kde-output-order-v1.xml
system(mkdir -p $$PWD/build)
system(wayland-scanner client-header $$ORDER_XML $$PWD/build/kde-output-order-v1-client.h)
system(wayland-scanner private-code $$ORDER_XML $$PWD/build/kde-output-order-v1.c)
INCLUDEPATH += $$PWD/build
SOURCES += build/kde-output-order-v1.c
