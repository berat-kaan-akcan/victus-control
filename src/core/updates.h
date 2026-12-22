#pragma once
#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

struct PackageUpdate {
    QString name, from, to;
    bool driver = false; // kernel, graphics, firmware or our own packages
    bool aur = false;
    bool operator==(const PackageUpdate &) const = default;
};

struct FirmwareUpdate {
    QString name, from, to;
    bool operator==(const FirmwareUpdate &) const = default;
};

bool isDriverPackage(const QString &name);
// Lines of "name old -> new", as checkupdates and paru -Qua print them. Drivers come first.
QList<PackageUpdate> parseUpdates(const QByteArray &repo, const QByteArray &aur = {});
// Output of "fwupdmgr get-updates --json".
QList<FirmwareUpdate> parseFirmwareUpdates(const QByteArray &json);
// "3:26.3.3-1" -> "26.3.3"
QString plainVersion(const QString &packageVersion);

// Why the computer needs a restart, or empty: "kernel" | "nvidia".
QString restartReason(const QString &root, const QString &runningKernel, const QString &nvidiaPackageVersion);
// Installed kernels our keyboard and battery drivers were not built for.
QStringList kernelsWithoutModules(const QString &root);

// What to run in a terminal. Skipped packages stay at their version (a partial upgrade).
QStringList updateCommand(const QStringList &skipped, bool haveArchUpdate);
