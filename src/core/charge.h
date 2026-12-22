#pragma once
#include "settings.h"

#include <QString>
#include <optional>

// Keeps the battery between two percentages. The firmware can only pause and resume charging.
class ChargePolicy {
public:
    // True while charging has to pause.
    bool pause(const Settings &s, std::optional<int> percent);

private:
    bool m_paused = true; // between the limits after a start: wait rather than top up
};

// The victus-battery driver below `root`.
class ChargeDevice {
public:
    explicit ChargeDevice(const QString &root = QStringLiteral("/"));
    bool present() const;
    // Writes only on a change. With `verify` it also asks the firmware and corrects it.
    // Empty on success or without the driver, otherwise what went wrong.
    QString apply(bool pause, bool verify = false);
    void forget() { m_last.reset(); }

private:
    QString m_path;
    std::optional<bool> m_last;
};
