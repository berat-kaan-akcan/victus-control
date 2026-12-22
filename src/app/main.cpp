#include "ui.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QtQml/QQmlExtensionPlugin>

Q_IMPORT_QML_PLUGIN(VictusKontrolPlugin)

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    setupUi(app);
    QQmlApplicationEngine engine;
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("VictusKontrol", "Main");
    return app.exec();
}
