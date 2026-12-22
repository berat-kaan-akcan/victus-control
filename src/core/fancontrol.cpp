#include "fancontrol.h"

#include <QDir>
#include <QFile>
#include <algorithm>
#include <cmath>

namespace {

constexpr double kCoolDown = 10; // degrees below the limit before the curve takes over again
constexpr double kHysteresis = 3; // ignore drops smaller than this, so the fans do not hunt

int wholeHundred(double rpm)
{
    return std::clamp(int(std::ceil(rpm / 100 - 1e-9)) * 100, 0, kMaxRpm);
}

QByteArray slurp(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll().trimmed() : QByteArray();
}

bool spit(const QString &path, int value)
{
    // Never create files: a missing attribute must be an error.
    QFile f(path);
    return f.open(QIODevice::WriteOnly | QIODevice::ExistingOnly | QIODevice::Unbuffered)
        && f.write(QByteArray::number(value)) > 0;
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

FanCommand FanPolicy::decide(const Settings &s, std::optional<double> cpu, std::optional<double> gpu)
{
    const double release = m_overheated ? kCoolDown : 0;
    const bool cpuHot = cpu && (m_overheated ? *cpu > s.cpuMaxTemp - release : *cpu >= s.cpuMaxTemp);
    const bool gpuHot = gpu && (m_overheated ? *gpu > s.gpuMaxTemp - release : *gpu >= s.gpuMaxTemp);
    m_overheated = cpuHot || gpuHot;
    if (m_overheated)
        return {FanCommand::Max, 0, 0, QStringLiteral("overheat")};

    if (s.fanMode == "max")
        return {FanCommand::Max, 0, 0, {}};
    if (s.fanMode != "fixed" && s.fanMode != "curve")
        return {};
    if (!cpu)
        return {FanCommand::Auto, 0, 0, QStringLiteral("no-sensor")};

    // Both parts share heat pipes, so both fans follow whichever is hotter.
    const double temp = std::max(*cpu, gpu.value_or(0));
    if (s.fanMode == "fixed") {
        const int floor = temp >= 70 ? rpmFromPercent(40) : 0;
        return {FanCommand::Manual, std::max(s.fixedRpm1, floor), std::max(s.fixedRpm2, floor), {}};
    }
    if (!m_curveTemp || temp > *m_curveTemp || temp < *m_curveTemp - kHysteresis)
        m_curveTemp = temp;
    return {FanCommand::Manual,
            wholeHundred(curveAt(s.fanCurve1, *m_curveTemp) * kMaxRpm / 100),
            wholeHundred(curveAt(s.fanCurve2, *m_curveTemp) * kMaxRpm / 100), {}};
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
