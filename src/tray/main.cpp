#include "settings.h"
#include "tray.h"

#include <QApplication>
#include <QStandardPaths>

int main(int argc, char **argv)
{
    // The plain theme talks to the panel directly and needs less than half the memory of the desktop's own.
    qputenv("QT_QPA_PLATFORMTHEME", "generic");
    QApplication app(argc, argv);
    app.setApplicationName("victus-kontrol");
    app.setApplicationDisplayName("Victus Kontrol");
    app.setDesktopFileName("victus-kontrol");
    app.setQuitOnLastWindowClosed(false);
    if (!loadSettings(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
                      + "/victus-kontrol/settings.json").trayIcon)
        return 0;
    Tray tray;
    return app.exec();
}
