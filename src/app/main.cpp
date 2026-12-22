#include "ui.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QtQml/QQmlExtensionPlugin>

Q_IMPORT_QML_PLUGIN(VictusKontrolPlugin)

// Lets a second start bring the open window to the front instead of adding another one.
class Instance : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.victuskontrol.App1")
public:
    QQuickWindow *window = nullptr;
public Q_SLOTS:
    Q_SCRIPTABLE void Activate(const QString &token)
    {
        if (!window)
            return;
        qputenv("XDG_ACTIVATION_TOKEN", token.toUtf8()); // Wayland raises a window only with this proof of a click
        if (window->visibility() == QWindow::Minimized)
            window->showNormal();
        window->raise();
        window->requestActivate();
    }
};

int main(int argc, char **argv)
{
    const QString token = qEnvironmentVariable("XDG_ACTIVATION_TOKEN"); // Qt takes it away at the start
    QGuiApplication app(argc, argv);
    QDBusConnection bus = QDBusConnection::sessionBus();
    Instance instance;
    bus.registerObject("/org/victuskontrol/App", &instance, QDBusConnection::ExportScriptableSlots);
    if (bus.isConnected() && !bus.registerService("org.victuskontrol.App")) {
        QDBusMessage call = QDBusMessage::createMethodCall("org.victuskontrol.App", "/org/victuskontrol/App",
                                                           "org.victuskontrol.App1", "Activate");
        call << token;
        if (bus.call(call, QDBus::Block, 3000).type() == QDBusMessage::ReplyMessage)
            return 0;
        // The other one does not answer, so open a window after all.
    }
    setupUi(app);
    QQmlApplicationEngine engine;
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("VictusKontrol", "Main");
    instance.window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
    return app.exec();
}
#include "main.moc"
