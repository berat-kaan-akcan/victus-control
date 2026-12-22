#include "updates.h"
#include "sysfs.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <algorithm>

namespace {

QList<PackageUpdate> parseLines(const QByteArray &text, bool aur)
{
    // The name ends up on a command line, so only what pacman itself allows is accepted.
    static const QRegularExpression line("^([a-zA-Z0-9@_+][a-zA-Z0-9@._+-]*) (\\S+) -> (\\S+)$");
    QList<PackageUpdate> out;
    for (const QByteArray &l : text.split('\n'))
        if (const auto m = line.match(QString::fromUtf8(l).trimmed()); m.hasMatch())
            out.append({m.captured(1), m.captured(2), m.captured(3), isDriverPackage(m.captured(1)), aur});
    return out;
}

} // namespace

bool isDriverPackage(const QString &name)
{
    static const QRegularExpression driver(
        "^(linux(-(cachyos|lts|zen|hardened|firmware).*|-headers)?|(lib32-|opencl-|libva-)?nvidia.*|(lib32-)?mesa"
        "|(lib32-)?vulkan-(intel|radeon)|intel-(ucode|media-driver)|sof-firmware|alsa-ucm-conf|victus-kontrol.*)$");
    return driver.match(name).hasMatch();
}

QList<PackageUpdate> parseUpdates(const QByteArray &repo, const QByteArray &aur)
{
    QList<PackageUpdate> out = parseLines(repo, false) + parseLines(aur, true);
    std::stable_sort(out.begin(), out.end(), [](auto &a, auto &b) {
        return a.driver != b.driver ? a.driver : a.aur != b.aur ? b.aur : a.name < b.name;
    });
    return out;
}

QList<FirmwareUpdate> parseFirmwareUpdates(const QByteArray &json)
{
    QList<FirmwareUpdate> out;
    for (const QJsonValue &d : QJsonDocument::fromJson(json).object()["Devices"].toArray()) {
        const QString to = d["Releases"][0]["Version"].toString();
        if (!to.isEmpty())
            out.append({d["Name"].toString(), d["Version"].toString(), to});
    }
    return out;
}

QString plainVersion(const QString &packageVersion)
{
    return packageVersion.section(':', -1).section('-', 0, 0);
}

QString restartReason(const QString &root, const QString &runningKernel, const QString &nvidiaPackageVersion)
{
    // pacman removes the modules of the old kernel, so nothing new can be loaded until a restart.
    if (!QFile::exists(root + "/usr/lib/modules/" + runningKernel + "/pkgbase"))
        return QStringLiteral("kernel");
    const QString loaded = QString::fromLatin1(slurp(root + "/sys/module/nvidia/version"));
    if (!loaded.isEmpty() && !nvidiaPackageVersion.isEmpty() && loaded != plainVersion(nvidiaPackageVersion))
        return QStringLiteral("nvidia");
    return {};
}

QStringList kernelsWithoutModules(const QString &root)
{
    QStringList out;
    const QDir modules(root + "/usr/lib/modules");
    for (const QString &kernel : modules.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString dir = modules.filePath(kernel);
        if (!QFile::exists(dir + "/pkgbase"))
            continue; // leftovers of a removed kernel
        for (const char *module : {"victus-battery", "hp-omen-extra"})
            if (QDir(dir + "/updates/dkms").entryList({QString::fromLatin1(module) + ".ko*"}).isEmpty()) {
                out.append(kernel);
                break;
            }
    }
    return out;
}

QStringList updateCommand(const QStringList &skipped, bool haveArchUpdate)
{
    if (!skipped.isEmpty())
        return {"sudo", "pacman", "-Syu", "--ignore", skipped.join(',')};
    if (haveArchUpdate)
        return {"arch-update"}; // also shows Arch news and updates AUR packages
    return {"sudo", "pacman", "-Syu"};
}
