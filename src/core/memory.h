#pragma once
#include <QList>
#include <QString>
#include <QStringList>
#include <optional>

struct MemInfo {
    qint64 totalMb = 0, availableMb = 0, swapUsedMb = 0, freeMb = 0;
    qint64 cacheMb = 0; // disk cache the kernel could give up
};

struct AppMemory {
    QString name;
    qint64 ramMb = 0, swapMb = 0;
    QStringList dirs; // control groups, one per systemd unit
    bool game = false; // by its desktop entry
    QStringList units() const;
};

std::optional<MemInfo> readMemInfo(const QString &root);
QString appNameFromUnit(const QString &unit);
// The name in the application's desktop entry, or the unit's own name.
QString appTitle(const QString &root, const QString &unit);
// Desktop applications of one user, largest RAM + swap first.
QList<AppMemory> readApps(const QString &root, uint uid);
