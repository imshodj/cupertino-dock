#include "backend.h"
#include "badges.h"
#include "config.h"
#include "dockmodel.h"
#include "foldermodel.h"
#include "iconprovider.h"
#include "thumbnails.h"

#include <QApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

static const QString Service = QStringLiteral("io.github.cupertinodock");

class Remote : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "io.github.cupertinodock")
public:
    using QObject::QObject;
public Q_SLOTS:
    Q_SCRIPTABLE void openSettings() { Q_EMIT settingsRequested(); }
    Q_SCRIPTABLE void quit() { QCoreApplication::quit(); }
Q_SIGNALS:
    void settingsRequested();
};

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("cupertino-dock"));
    app.setApplicationDisplayName(QStringLiteral("Cupertino Dock"));
    app.setDesktopFileName(QStringLiteral("cupertino-dock"));
    app.setQuitOnLastWindowClosed(false);
    const QStringList args = app.arguments();

    auto bus = QDBusConnection::sessionBus();
    if (!bus.registerService(Service)) {
        const bool quit = args.contains(QStringLiteral("--quit"));
        bus.call(QDBusMessage::createMethodCall(Service, QStringLiteral("/"), Service, quit ? QStringLiteral("quit") : QStringLiteral("openSettings")));
        return 0;
    }
    if (args.contains(QStringLiteral("--quit"))) return 0;
    if (!QGuiApplication::platformName().startsWith(QLatin1String("wayland")))
        qFatal("Cupertino Dock needs a Plasma Wayland session.");

    QQuickStyle::setStyle(QStringLiteral("Basic"));
    Config config;
    Badges badges;
    Thumbnails thumbs;
    DockModel model(&config, &badges, &thumbs);
    Backend backend(&config, &model);
    Remote remote;
    bus.registerObject(QStringLiteral("/"), &remote, QDBusConnection::ExportScriptableSlots);

    qmlRegisterType<FolderModel>("Cupertino", 1, 0, "FolderModel");
    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("icon"), new IconProvider);
    engine.addImageProvider(QStringLiteral("window"), new ThumbnailProvider(&thumbs));
    engine.rootContext()->setContextProperty(QStringLiteral("config"), &config);
    engine.rootContext()->setContextProperty(QStringLiteral("dockModel"), &model);
    engine.rootContext()->setContextProperty(QStringLiteral("backend"), &backend);
    QObject::connect(&remote, &Remote::settingsRequested, &model, &DockModel::settingsRequested);
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    if (args.contains(QStringLiteral("--settings"))) Q_EMIT model.settingsRequested();
    return app.exec();
}
#include "main.moc"
