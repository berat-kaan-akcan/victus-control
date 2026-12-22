#include "daemon.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusError>
#include <QFile>
#include <QSocketNotifier>
#include <csignal>
#include <sys/signalfd.h>
#include <systemd/sd-daemon.h>

static const char kService[] = "org.victuskontrol.Daemon";
static const char kPath[] = "/org/victuskontrol/Daemon";

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QCommandLineParser args;
    args.addOptions({
        {"root", "Directory that holds sys/ and proc/.", "dir", "/"},
        {"state", "Settings file.", "file", "/var/lib/victus-kontrol/settings.json"},
        {"session", "Use the session bus without authorization (for tests)."},
        {"failsafe", "Put the fans into the safe state and exit."},
    });
    args.process(app);
    const QString root = args.value("root");

    if (args.isSet("failsafe")) {
        // systemd runs this after the daemon is gone, however it ended.
        const bool crashed = qEnvironmentVariable("SERVICE_RESULT", "success") != "success";
        const bool max = crashed && loadSettings(args.value("state")).fanFailsafe == "max";
        const QString error = FanDevice(root).apply({max ? FanCommand::Max : FanCommand::Auto, 0, 0, {}});
        if (!error.isEmpty())
            qWarning("failsafe: %s", qPrintable(error));
        // Without the service nobody would resume charging.
        const QString chargeError = ChargeDevice(root).apply(false);
        if (!chargeError.isEmpty())
            qWarning("failsafe: %s", qPrintable(chargeError));
        return error.isEmpty() ? 0 : 1;
    }

    const bool session = args.isSet("session");
    if (Telemetry(root).read().boardName != "8BBE") {
        qWarning("This computer is not a supported model (board 8BBE); not touching the fans.");
        return 0;
    }

    sigset_t stopSignals;
    sigemptyset(&stopSignals);
    sigaddset(&stopSignals, SIGTERM);
    sigaddset(&stopSignals, SIGINT);
    sigprocmask(SIG_BLOCK, &stopSignals, nullptr);
    QSocketNotifier onSignal(signalfd(-1, &stopSignals, SFD_CLOEXEC), QSocketNotifier::Read);
    QObject::connect(&onSignal, &QSocketNotifier::activated, &app, &QCoreApplication::quit);

    Daemon daemon({root, args.value("state"), !session});
    QDBusConnection bus = session ? QDBusConnection::sessionBus() : QDBusConnection::systemBus();
    if (!bus.registerObject(kPath, &daemon, QDBusConnection::ExportScriptableSlots) || !bus.registerService(kService)) {
        qCritical("D-Bus: %s", qPrintable(bus.lastError().message()));
        return 1;
    }
    QDBusConnection::systemBus().connect("org.freedesktop.login1", "/org/freedesktop/login1",
                                         "org.freedesktop.login1.Manager", "PrepareForSleep",
                                         &daemon, SLOT(onPrepareForSleep(bool)));
    daemon.start();
    sd_notify(0, "READY=1");
    const int code = app.exec();
    daemon.stop();
    return code;
}
