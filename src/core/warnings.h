#pragma once
#include "ssd.h"
#include <QJsonObject>
#include <QList>
#include <QtGlobal>
#include <optional>

// Each decides when to speak up. Times are milliseconds since 1970; a gap (the computer slept) starts over.

// The processor stayed hot for half a minute. Speaks again only after it has cooled down in between.
class HeatWarning {
public:
    // The average temperature when it is time to warn.
    std::optional<int> alarm(std::optional<double> temp, int limit, qint64 nowMs);

private:
    struct Sample {
        qint64 time;
        double temp;
    };
    QList<Sample> m_samples;
    bool m_warned = false;
    std::optional<qint64> m_last;
};

// Once each time the battery runs down to the limit.
class BatteryWarning {
public:
    bool alarm(std::optional<int> percent, std::optional<bool> plugged, int limit);

private:
    bool m_warned = false;
};

// The graphics card has been awake for long without work. Once until it sleeps again.
class IdleGpuWarning {
public:
    // True when it is time to ask the card how busy it is. `needed`: a screen hangs on it.
    bool due(bool awake, bool needed, int minutes, qint64 nowMs);
    // Takes the answer. A single quiet moment is not enough.
    bool alarm(std::optional<int> utilization, qint64 nowMs);

private:
    std::optional<qint64> m_since;
    qint64 m_seen = 0;
    int m_quiet = 0;
    bool m_warned = false;
};

// A disk reports trouble or its health fell to the limit. Data errors are told again only when there are more of them,
// wear once and again when the life is used up, the rest once a day while it lasts.
class SsdWarning {
public:
    // `said` is what an earlier run left behind, so a restart does not repeat everything.
    explicit SsdWarning(const QJsonObject &said = {}) : m_said(said) {}
    // What to tell about this disk now. Empty when there is nothing new.
    QString alarm(const QString &disk, const SsdHealth &health, int limit, qint64 nowMs);
    QJsonObject said() const { return m_said; }

private:
    QJsonObject m_said; // disk: { problem: number of errors, percent left or time }
};
