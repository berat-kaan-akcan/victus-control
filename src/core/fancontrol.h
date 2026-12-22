#pragma once
#include "settings.h"

#include <QString>
#include <optional>

constexpr int kMaxRpm = 5800; // board 8BBE, derived from the driver's pwm/rpm scale
constexpr int kMinRpm = 2000;

struct FanCommand {
    enum Mode { Max = 0, Manual = 1, Auto = 2 }; // same numbers as pwm1_enable
    Mode mode = Auto;
    int rpm1 = 0, rpm2 = 0;
    QString reason; // empty | overheat | no-sensor
    bool operator==(const FanCommand &) const = default;
};

int rpmFromPercent(int percent);
int percentFromRpm(int rpm);
int pwmFromRpm(int rpm);
double curveAt(const QList<CurvePoint> &curve, double temp);

// Decides what the fans should do. Holds the state needed to avoid flapping.
class FanPolicy {
public:
    FanCommand decide(const Settings &s, std::optional<double> cpuTemp, std::optional<double> gpuTemp);

private:
    bool m_overheated = false;
    std::optional<double> m_curveTemp;
};

// The hp-wmi hwmon device below `root`.
class FanDevice {
public:
    explicit FanDevice(const QString &root = QStringLiteral("/"));
    bool present() const { return !m_dir.isEmpty(); }
    // Empty on success, otherwise what went wrong.
    QString apply(const FanCommand &c);
    // Forget the last command so the next apply() writes again (after resume).
    void forget() { m_last.reset(); }

private:
    QString m_dir;
    std::optional<FanCommand> m_last;
};
