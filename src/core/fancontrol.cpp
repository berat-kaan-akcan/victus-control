#include "fancontrol.h"
#include "sysfs.h"

#include <QDir>
#include <algorithm>
#include <cmath>

namespace {

constexpr double kCoolDown = 10; // degrees below the limit before the curve takes over again
constexpr double kStalled = 75; // fans must turn from here on, whoever drives them
constexpr double kAverageOver = 8; // decisions, 2 seconds apart
constexpr double kCoolEnough = 60; // the firmware may have its two minutes without fans
constexpr int kStalledRpm = 1000;
constexpr double kHysteresis = 3; // ignore drops smaller than this, so the fans do not hunt

int wholeHundred(double rpm)
{
    return std::clamp(int(std::ceil(rpm / 100 - 1e-9)) * 100, 0, kMaxRpm);
}

} // namespace

int rpmFromPercent(int percent) { return wholeHundred(percent * kMaxRpm / 100.0); }
int percentFromRpm(int rpm) { return int(std::lround(rpm * 100.0 / kMaxRpm)); }
int pwmFromRpm(int rpm) { return std::min(255, int(std::ceil(rpm * 255.0 / kMaxRpm))); }

double curveAt(const QList<CurvePoint> &c, double temp)
{
    if (c.isEmpty())
        return 100;
    if (temp <= c.first().temp)
        return c.first().percent;
    for (int i = 1; i < c.size(); ++i) {
        const CurvePoint &a = c[i - 1], &b = c[i];
        if (temp <= b.temp)
            return a.percent + (temp - a.temp) * (b.percent - a.percent) / (b.temp - a.temp);
    }
    return c.last().percent;
}

FanCommand FanPolicy::curve(const Settings &s, double temp)
{
    if (!m_curveTemp || temp > *m_curveTemp || temp < *m_curveTemp - kHysteresis)
        m_curveTemp = temp;
    return {FanCommand::Manual,
            wholeHundred(curveAt(s.fanCurve1, *m_curveTemp) * kMaxRpm / 100),
            wholeHundred(curveAt(s.fanCurve2, *m_curveTemp) * kMaxRpm / 100), {}};
}

FanCommand FanPolicy::automatic(std::optional<int> fanRpm)
{
    if (!m_average)
        return {};
    const double temp = *m_average;
    const bool lettingGo = m_lastMode && *m_lastMode != FanCommand::Auto && !m_bridging;
    if (lettingGo ? temp >= kCoolEnough : temp >= kStalled && fanRpm && *fanRpm < kStalledRpm)
        m_bridging = true;
    else if (temp < kCoolEnough)
        m_bridging = false;
    if (!m_bridging)
        return {};
    FanCommand c = curve(Settings(), temp);
    c.reason = QStringLiteral("handover");
    return c;
}

FanCommand FanPolicy::decide(const Settings &s, std::optional<double> cpu, std::optional<double> gpu,
                             std::optional<int> fanRpm)
{
    const FanCommand c = choose(s, cpu, gpu, fanRpm);
    m_lastMode = c.mode;
    return c;
}

FanCommand FanPolicy::choose(const Settings &s, std::optional<double> cpu, std::optional<double> gpu,
                             std::optional<int> fanRpm)
{
    if (cpu) {
        const double hottest = std::max(*cpu, gpu.value_or(0));
        m_average = m_average ? *m_average + (hottest - *m_average) / kAverageOver
                              : std::min(hottest, kCoolEnough); // the first reading may be a spike
    } else {
        m_average.reset();
    }
    const double release = m_overheated ? kCoolDown : 0;
    const bool cpuHot = cpu && (m_overheated ? *cpu > s.cpuMaxTemp - release : *cpu >= s.cpuMaxTemp);
    const bool gpuHot = gpu && (m_overheated ? *gpu > s.gpuMaxTemp - release : *gpu >= s.gpuMaxTemp);
    m_overheated = cpuHot || gpuHot;
    if (m_overheated)
        return {FanCommand::Max, 0, 0, QStringLiteral("overheat")};

    if (s.fanMode != "fixed" && s.fanMode != "curve" && s.fanMode != "max")
        return automatic(fanRpm);
    m_bridging = false;
    if (s.fanMode == "max")
        return {FanCommand::Max, 0, 0, {}};
    if (!cpu)
        return {FanCommand::Auto, 0, 0, QStringLiteral("no-sensor")};

    // Both parts share heat pipes, so both fans follow whichever is hotter.
    const double temp = std::max(*cpu, gpu.value_or(0));
    if (s.fanMode == "fixed") {
        const int floor = temp >= 70 ? rpmFromPercent(40) : 0;
        return {FanCommand::Manual, std::max(s.fixedRpm1, floor), std::max(s.fixedRpm2, floor), {}};
    }
    return curve(s, temp);
}

FanDevice::FanDevice(const QString &root)
{
    const QDir base(root + "/sys/class/hwmon");
    for (const QString &n : base.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (slurp(base.filePath(n) + "/name") == "hp")
            m_dir = base.filePath(n);
    }
}

QString FanDevice::apply(const FanCommand &c)
{
    if (!present())
        return QStringLiteral("hp-wmi fan device not found");
    if (m_last && m_last->mode == c.mode && m_last->rpm1 == c.rpm1 && m_last->rpm2 == c.rpm2)
        return {};

    const QString enable = m_dir + "/pwm1_enable";
    if (!m_last && c.mode == FanCommand::Auto && slurp(enable) == QByteArray::number(FanCommand::Auto)) {
        m_last = c;
        return {};
    }
    QString error;
    if (!m_last || m_last->mode != c.mode) {
        if (!spit(enable, c.mode))
            error = QStringLiteral("could not set fan mode");
        else if (slurp(enable).toInt() != c.mode)
            error = QStringLiteral("fan mode was not accepted");
    }
    if (error.isEmpty() && c.mode == FanCommand::Manual
        && !(spit(m_dir + "/pwm1", pwmFromRpm(c.rpm1)) && spit(m_dir + "/pwm2", pwmFromRpm(c.rpm2))))
        error = QStringLiteral("could not set fan speed");

    if (!error.isEmpty()) {
        m_last.reset();
        spit(enable, FanCommand::Auto);
        return error;
    }
    m_last = c;
    return {};
}
