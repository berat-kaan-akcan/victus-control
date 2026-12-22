#include "sourcemodes.h"

#include <QFile>
#include <QHash>
#include <QProcess>

namespace {

// The built-in panel of this model runs at 60 or 144 Hz.
const QString kSlow = QStringLiteral("kscreen-doctor output.eDP-1.mode.1920x1080@60");
const QString kFast = QStringLiteral("kscreen-doctor output.eDP-1.mode.1920x1080@144");

QString fromKde(const QString &profile)
{
    if (profile == "power-saver")
        return QStringLiteral("low-power");
    return profile == "balanced" || profile == "performance" ? profile : QString();
}

// "[AC][Performance]PowerProfile" -> value
QHash<QString, QString> readAll(const QString &path)
{
    QHash<QString, QString> out;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return out;
    QString group;
    for (const QByteArray &raw : f.readAll().split('\n')) {
        const QString line = QString::fromUtf8(raw).trimmed();
        if (line.startsWith('['))
            group = line;
        else if (const int eq = line.indexOf('='); eq > 0)
            out.insert(group + line.left(eq), line.mid(eq + 1));
    }
    return out;
}

// KDE's own tool takes the file lock and keeps everything else in the file as it is.
QString write(const QString &path, const QString &source, const QString &group, const QString &key, const QString &value)
{
    QStringList args{"--file", path, "--group", source, "--group", group, "--key", key};
    if (value.isEmpty() && group == "RunScript")
        args << "--delete" << "";
    else
        args << value;
    QProcess p;
    p.start("kwriteconfig6", args);
    if (!p.waitForStarted(2000))
        return QStringLiteral("kwriteconfig6 not found");
    if (!p.waitForFinished(3000) || p.exitCode() != 0)
        return QStringLiteral("could not write %1").arg(path);
    return {};
}

} // namespace

SourceModes readSourceModes(const QString &path)
{
    const auto all = readAll(path);
    return {fromKde(all.value("[AC][Performance]PowerProfile")),
            fromKde(all.value("[Battery][Performance]PowerProfile")),
            all.value("[Battery][RunScript]ProfileLoadCommand") == kSlow};
}

QString writeSourceMode(const QString &path, const QString &source, const QString &mode)
{
    if (source != "plugged" && source != "battery")
        return QStringLiteral("unknown power source");
    const QString profile = mode == "low-power" ? QStringLiteral("power-saver") : mode;
    if (!mode.isEmpty() && fromKde(profile) != mode)
        return QStringLiteral("unknown mode");
    if (source == "plugged")
        return write(path, "AC", "Performance", "PowerProfile", profile);
    // Unplugging a nearly empty battery loads LowBattery without passing through Battery.
    const QString problem = write(path, "Battery", "Performance", "PowerProfile", profile);
    return problem.isEmpty() ? write(path, "LowBattery", "Performance", "PowerProfile", profile) : problem;
}

QString writeSlowScreenOnBattery(const QString &path, bool on)
{
    const auto all = readAll(path);
    const std::pair<QString, QString> wanted[] = {{"AC", kFast}, {"Battery", kSlow}, {"LowBattery", kSlow}};
    const auto current = [&](const QString &source) {
        return all.value('[' + source + "][RunScript]ProfileLoadCommand");
    };
    if (on) {
        for (const auto &[source, command] : wanted)
            if (!current(source).isEmpty() && current(source) != command)
                return QStringLiteral("another command is already set in the KDE power settings");
    }
    for (const auto &[source, command] : wanted) {
        if (!on && current(source) != command)
            continue;
        const QString problem = write(path, source, "RunScript", "ProfileLoadCommand", on ? command : QString());
        if (!problem.isEmpty())
            return problem;
    }
    return {};
}
