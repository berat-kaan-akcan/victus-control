#include "battery.h"

#include <QFile>
#include <algorithm>
#include <cmath>

namespace {
constexpr double kSmoothSeconds = 120;
constexpr double kSettleSeconds = 45; // measured on a WK04070XL: it starts anywhere and creeps to the real power
constexpr int kLongestStep = 120; // UPower writes every 30 seconds; a longer gap means the computer slept
constexpr int kRest = 1200, kStep = 180; // seconds
constexpr double kSmallStep = 2; // percent; more than that in one step means the computer was off
constexpr double kNoPower = 0.5;

void sortByTime(QList<HistoryPoint> &points)
{
    points.removeIf([](const HistoryPoint &p) { return p.state == HistoryPoint::Unknown; });
    std::stable_sort(points.begin(), points.end(), [](auto &a, auto &b) { return a.time < b.time; });
}
}

QList<HistoryPoint> cropped(QList<HistoryPoint> points, qint64 from, qint64 to)
{
    sortByTime(points);
    QList<HistoryPoint> out;
    for (HistoryPoint p : std::as_const(points)) {
        if (p.time > to)
            break;
        if (p.time <= from) {
            p.time = from;
            out = {p};
        } else {
            out.append(p);
        }
    }
    for (qsizetype i = 1; i < out.size(); ++i) {
        HistoryPoint rest = out[i - 1];
        if (out[i].time - rest.time <= kRest || out[i].value == rest.value || std::abs(out[i].value - rest.value) > kSmallStep)
            continue;
        rest.time = out[i].time - kStep;
        out.insert(i++, rest);
    }
    if (!out.isEmpty() && out.last().time < to) {
        out.append(out.last());
        out.last().time = to;
    }
    return out;
}

std::optional<double> averageWatts(QList<HistoryPoint> points, qint64 from, qint64 to, int minSeconds)
{
    sortByTime(points);
    double energy = 0, seconds = 0;
    for (qsizetype i = 0; i < points.size(); ++i) {
        const HistoryPoint &p = points[i];
        if (p.time < from || p.time >= to || p.state != HistoryPoint::Discharging || p.value < kNoPower)
            continue;
        const qint64 end = i + 1 < points.size() ? points[i + 1].time : to;
        const double step = std::min<qint64>(end - p.time, kLongestStep);
        energy += p.value * step;
        seconds += step;
    }
    return seconds > 0 && seconds >= minSeconds ? std::optional(energy / seconds) : std::nullopt;
}

void SmoothWatts::add(double watts, double seconds)
{
    if (watts < kNoPower)
        return; // the battery has not noticed the change of source yet
    m_seconds += seconds;
    m_weight += seconds;
    const double share = m_weight > 0 ? std::max(1 - std::exp(-seconds / kSmoothSeconds), seconds / m_weight) : 1;
    m_value = m_value ? *m_value + (watts - *m_value) * share : watts;
}

void SmoothWatts::start(double watts)
{
    m_value = watts;
    m_weight = 60;
}

std::optional<int> minutesFor(double wattHours, std::optional<double> watts)
{
    if (!watts || *watts < kNoPower || wattHours <= 0)
        return std::nullopt;
    const double minutes = wattHours / *watts * 60;
    return minutes < 4 * 24 * 60 ? std::optional(int(std::lround(minutes))) : std::nullopt;
}

QString durationText(int minutes)
{
    const int hours = minutes / 60, rest = minutes % 60;
    if (!hours)
        return QString("%1 dk").arg(rest);
    return rest ? QString("%1 sa %2 dk").arg(hours).arg(rest) : QString("%1 sa").arg(hours);
}

void BatteryClock::read(const Snapshot &s, double seconds)
{
    const bool changed = s.batteryStatus != m_last.batteryStatus;
    if (changed) {
        m_watts = {};
        m_settle = m_last.batteryStatus.isEmpty() ? 0 : kSettleSeconds;
    }
    m_last = s;
    if (m_settle > 0) {
        m_settle -= changed ? 0 : seconds;
        return;
    }
    if (s.batteryWatts && (discharging() || charging()))
        m_watts.add(*s.batteryWatts, seconds);
}

void BatteryClock::expect(std::optional<double> watts)
{
    if (watts && discharging() && m_watts.seconds() < 60)
        m_watts.start(*watts);
}

std::optional<int> BatteryClock::minutes(int stopPercent) const
{
    if (!m_last.batteryWh)
        return std::nullopt;
    if (discharging())
        return minutesFor(*m_last.batteryWh, watts());
    if (charging() && m_last.batteryFullWh)
        return minutesFor(*m_last.batteryFullWh * stopPercent / 100 - *m_last.batteryWh, watts());
    return std::nullopt;
}

QList<HealthEntry> readHealth(const QString &path)
{
    QList<HealthEntry> out;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return out;
    for (const QByteArray &line : f.readAll().split('\n')) {
        const QList<QByteArray> parts = line.simplified().split(' ');
        if (parts.size() != 3)
            continue;
        const HealthEntry e{QDate::fromString(QString::fromLatin1(parts[0]), Qt::ISODate), parts[1].toDouble(), parts[2].toDouble()};
        if (e.day.isValid() && e.fullWh > 0 && e.designWh > 0 && (out.isEmpty() || out.last().day < e.day))
            out.append(e);
    }
    return out;
}

bool recordHealth(const QString &path, const HealthEntry &e)
{
    if (!e.day.isValid() || e.fullWh <= 0 || e.designWh <= 0)
        return false;
    const QList<HealthEntry> known = readHealth(path);
    if (!known.isEmpty() && known.last().day >= e.day)
        return true;
    QFile f(path);
    const QByteArray line = e.day.toString(Qt::ISODate).toLatin1() + ' ' + QByteArray::number(e.fullWh, 'f', 2) + ' '
        + QByteArray::number(e.designWh, 'f', 2) + '\n';
    // The leading newline ends a line that a power cut left half written; empty lines are skipped.
    return f.open(QIODevice::Append) && f.write('\n' + line) == line.size() + 1;
}
