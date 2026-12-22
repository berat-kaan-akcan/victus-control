#pragma once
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
