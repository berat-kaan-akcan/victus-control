#include "sysfs.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDBusVariant>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

// What a press of the OMEN key does. KDE starts it through the actions in victus-kontrol.desktop:
//   victus-key power   the next power mode
//   victus-key fans    full speed, and back at the next press

namespace {

constexpr int kTimeoutMs = 5000;

// The desktop's own short message in the middle of the screen.
void show(const QString &method, const QVariantList &args)
{
    QDBusMessage call = QDBusMessage::createMethodCall("org.kde.plasmashell", "/org/kde/osdService", "org.kde.osdService", method);
    call.setArguments(args);
    call.setAutoStartService(false);
    QDBusConnection::sessionBus().call(call, QDBus::Block, kTimeoutMs);
}

int fail(const QString &what, const QString &why)
{
    qWarning("%s: %s", qPrintable(what), qPrintable(why));
    show("showText", {"dialog-error", what});
    return 1;
}

int nextPowerMode()
{
    static const QString service = "org.freedesktop.UPower.PowerProfiles", path = "/org/freedesktop/UPower/PowerProfiles";
    static const QStringList modes{"power-saver", "balanced", "performance"};
    const auto property = [](const QString &method) {
        return QDBusMessage::createMethodCall(service, path, "org.freedesktop.DBus.Properties", method) << service << "ActiveProfile";
    };
    const QDBusReply<QDBusVariant> now = QDBusConnection::systemBus().call(property("Get"), QDBus::Block, kTimeoutMs);
    if (!now.isValid())
        return fail("Güç modu değiştirilemedi", now.error().message());
    const QString next = modes[(modes.indexOf(now.value().variant().toString()) + 1) % modes.size()];
    const QDBusMessage answer = QDBusConnection::systemBus().call(
        property("Set") << QVariant::fromValue(QDBusVariant(next)), QDBus::Block, kTimeoutMs);
    if (answer.type() == QDBusMessage::ErrorMessage)
        return fail("Güç modu değiştirilemedi", answer.errorMessage());
    show("powerProfileChanged", {next});
    return 0;
}

int fullFans()
{
    static const QMap<QString, QString> names{{"auto", "Fanlar otomatik"}, {"fixed", "Fanlar sabit devirde"},
                                              {"curve", "Fanlar eğriyle"}, {"max", "Fanlar tam hızda"}};
    // The mode to come back to; forgotten when the user logs out.
    const QString memory = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + "/victus-kontrol-fans";
    const auto daemon = [](const QString &method) {
        return QDBusMessage::createMethodCall("org.victuskontrol.Daemon", "/org/victuskontrol/Daemon", "org.victuskontrol.Daemon1", method);
    };
    const QDBusReply<QString> reply = QDBusConnection::systemBus().call(daemon("Status"), QDBus::Block, kTimeoutMs);
    if (!reply.isValid())
        return fail("Fanlar değiştirilemedi", reply.error().message());
    const QJsonObject status = QJsonDocument::fromJson(reply.value().toUtf8()).object();
    const QString own = status["fanMode"].toString(), game = status["gameFans"].toString();
    QString next = "max";
    if ((game.isEmpty() ? own : game) == "max") {
        next = own != "max" ? own : QString::fromUtf8(slurp(memory)); // `own` waits behind the game's
        if (next == "max" || !names.contains(next))
            next = "auto";
    } else {
        QFile f(memory);
        if (!f.open(QIODevice::WriteOnly) || f.write(own.toUtf8()) < 0)
            qWarning("%s: %s", qPrintable(memory), qPrintable(f.errorString()));
    }
    const QDBusReply<QString> done = QDBusConnection::systemBus().call(daemon("SetFanMode") << next, QDBus::Block, kTimeoutMs);
    const QString problem = done.isValid() ? done.value() : done.error().message();
    if (!problem.isEmpty())
        return fail("Fanlar değiştirilemedi", problem);
    show("showText", {"victus-kontrol", names[next]});
    return 0;
}

} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const QString what = app.arguments().value(1);
    if (what == "power")
        return nextPowerMode();
    if (what == "fans")
        return fullFans();
    fprintf(stderr, "Usage: victus-key power|fans\n");
    return 2;
}
