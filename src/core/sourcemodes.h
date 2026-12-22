#pragma once
#include <QString>

// Which power mode the desktop switches to when the charger is plugged in or removed.
// KDE owns this setting (powerdevilrc), so it keeps working while the app is closed.
// Modes: low-power | balanced | performance, or empty for "do not change".
struct SourceModes {
    QString plugged, battery;
    bool slowScreenOnBattery = false; // 60 Hz on battery, 144 Hz when plugged in
    bool operator==(const SourceModes &) const = default;
};

SourceModes readSourceModes(const QString &powerdevilrc);
// `source` is "plugged" or "battery". Returns an empty string or what went wrong.
QString writeSourceMode(const QString &powerdevilrc, const QString &source, const QString &mode);
// Uses KDE's "run a command on profile change"; refuses to replace a command it did not write.
QString writeSlowScreenOnBattery(const QString &powerdevilrc, bool on);
