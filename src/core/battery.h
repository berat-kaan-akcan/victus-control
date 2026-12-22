#pragma once
#include "telemetry.h"

#include <QDate>
#include <QList>
#include <QString>
#include <optional>

// One line of the history UPower keeps. The value is a percentage or a power in watts.
struct HistoryPoint {
    enum State { Unknown = 0, Charging = 1, Discharging = 2 };
    qint64 time = 0; // seconds since 1970
    double value = 0;
    uint state = Unknown;
    bool operator==(const HistoryPoint &) const = default;
};

// The points from `from` to `to`, oldest first. The value at both edges is filled in, because UPower only
// writes down changes. A battery that rested for hours and then moved by a percent did not move all the time.
QList<HistoryPoint> cropped(QList<HistoryPoint> points, qint64 from, qint64 to);
// What the computer used on battery in that time. Empty when it ran on battery for less than `minSeconds`.
std::optional<double> averageWatts(QList<HistoryPoint> points, qint64 from, qint64 to, int minSeconds);

// The momentary power jumps with every click, so remaining times are worked out from a moving average. Until
// there are two minutes of readings all of them count the same, or the very first one would decide everything.
class SmoothWatts {
public:
    void add(double watts, double seconds); // since the last reading
    void start(double watts); // a guess that counts as much as one minute of readings
    std::optional<double> value() const { return m_value; }
    double seconds() const { return m_seconds; } // measured so far

private:
    std::optional<double> m_value;
    double m_seconds = 0, m_weight = 0;
};

// Empty when the answer would be meaningless: no power flowing, nothing left, or longer than four days.
std::optional<int> minutesFor(double wattHours, std::optional<double> watts);
QString durationText(int minutes); // "3 sa 20 dk"

// Remaining time, from one reading after the other.
class BatteryClock {
public:
    void read(const Snapshot &s, double seconds); // since the last reading
    // What was used lately, so that the first answer is not just what this very moment needs.
    void expect(std::optional<double> watts);
    std::optional<double> watts() const { return m_watts.value(); }
    // On battery until it is empty, while charging until `stopPercent`.
    std::optional<int> minutes(int stopPercent) const;
    bool discharging() const { return m_last.batteryStatus == "Discharging"; }
    bool charging() const { return m_last.batteryStatus == "Charging"; }

private:
    Snapshot m_last;
    SmoothWatts m_watts;
    double m_settle = 0; // seconds until the battery reports the right power after the charger came or went
};

struct HealthEntry {
    QDate day;
    double fullWh = 0, designWh = 0;
    double percent() const { return 100.0 * fullWh / designWh; }
};
QList<HealthEntry> readHealth(const QString &path);
// Appends a line unless this day (or a later one) is there already.
bool recordHealth(const QString &path, const HealthEntry &entry);
