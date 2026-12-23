#include "warnings.h"

namespace {

constexpr qint64 kHotMs = 30'000;
constexpr qint64 kHeatRestMs = 15 * 60'000;
constexpr qint64 kGapMs = 120'000;
constexpr int kCooledBy = 10;
constexpr int kBusyPercent = 5;
constexpr int kQuietLooks = 3;
constexpr qint64 kDayMs = 24 * 3600'000;

bool gap(qint64 before, qint64 now)
{
    return now < before || now - before > kGapMs;
}

} // namespace

std::optional<int> HeatWarning::alarm(std::optional<double> temp, int limit, qint64 nowMs)
{
    if (!temp || (!m_samples.isEmpty() && gap(m_samples.last().time, nowMs)))
        m_samples.clear();
    if (!temp)
        return std::nullopt;
    if (*temp <= limit - kCooledBy) {
        m_warned = false;
        m_samples.clear(); // the heat before must not count towards the next warning
    }
    m_samples.append({nowMs, *temp});
    while (m_samples.size() > 1 && m_samples[1].time <= nowMs - kHotMs)
        m_samples.removeFirst();
    if (m_warned || nowMs - m_samples.first().time < kHotMs || (m_last && qAbs(nowMs - *m_last) < kHeatRestMs))
        return std::nullopt;
    double sum = 0;
    for (const Sample &s : std::as_const(m_samples))
        sum += s.temp;
    const double average = sum / m_samples.size();
    if (average < limit)
        return std::nullopt;
    m_warned = true;
    m_last = nowMs;
    return qRound(average);
}

bool BatteryWarning::alarm(std::optional<int> percent, std::optional<bool> plugged, int limit)
{
    const bool low = percent && *percent <= limit && plugged == false;
    const bool speak = low && !m_warned;
    m_warned = low;
    return speak;
}

bool IdleGpuWarning::due(bool awake, bool needed, int minutes, qint64 nowMs)
{
    if (!awake || needed || (m_since && gap(m_seen, nowMs))) {
        m_since.reset();
        m_quiet = 0;
        m_warned = m_warned && awake;
    }
    m_seen = nowMs;
    if (!awake || needed)
        return false;
    if (!m_since)
        m_since = nowMs;
    return !m_warned && nowMs - *m_since >= minutes * qint64(60'000);
}

bool IdleGpuWarning::alarm(std::optional<int> utilization, qint64 nowMs)
{
    if (!utilization || *utilization > kBusyPercent) {
        m_since = nowMs;
        m_quiet = 0;
        return false;
    }
    m_warned = ++m_quiet >= kQuietLooks;
    return m_warned;
}

QString SsdWarning::alarm(const QString &disk, const SsdHealth &health, int limit, qint64 nowMs)
{
    static const char *const names[] = {"readonly", "degraded", "spare", "errors", "worn", "hot"};
    QList<SsdProblem> problems = health.problems();
    if (health.used < 100 && health.percent() <= limit)
        problems.append({SsdProblem::Worn, QString("Sağlığı %%1 kaldı. Yeni bir disk planla, önemli dosyalarının yedeği olsun.").arg(health.percent())});
    QJsonObject said = m_said[disk].toObject();
    QStringList out;
    for (const SsdProblem &p : std::as_const(problems)) {
        const QString name = names[p.kind];
        const bool first = !said.contains(name);
        const qint64 before = said[name].toInteger();
        qint64 value = nowMs;
        bool speak = first || qAbs(nowMs - before) >= kDayMs;
        if (p.kind == SsdProblem::Errors) {
            value = health.mediaErrors;
            speak = first || value > before;
        } else if (p.kind == SsdProblem::Worn) {
            value = health.percent();
            speak = first || (value == 0 && before > 0);
        }
        if (!speak)
            continue;
        said[name] = value;
        out += p.text;
    }
    if (!out.isEmpty())
        m_said[disk] = said;
    return out.join(' ');
}
