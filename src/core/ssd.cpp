#include "ssd.h"

namespace {

constexpr int kKelvin = 273;

std::optional<int> number(const QVariantMap &m, const QString &key)
{
    bool ok = false;
    const int v = m.value(key).toInt(&ok);
    return ok ? std::optional(v) : std::nullopt;
}

std::optional<int> celsius(const QVariantMap &m, const QString &key)
{
    const auto v = number(m, key);
    return v && *v > 0 ? std::optional(*v - kKelvin) : std::nullopt; // 0 is "not reported"
}

} // namespace

std::optional<qint64> SsdHealth::hoursLeft() const
{
    // Counted in whole percent, so the first few say little about the pace.
    if (used < 3 || used >= 100 || hours <= 0)
        return std::nullopt;
    return hours * (100 - used) / used;
}

QList<SsdProblem> SsdHealth::problems() const
{
    QList<SsdProblem> out;
    if (warnings.contains("readonly"))
        out.append({SsdProblem::ReadOnly, "Disk kendini salt okunur yaptı, artık yazamıyor. Dosyalarını hemen yedekle ve diski değiştir."});
    if (warnings.contains("degraded"))
        out.append({SsdProblem::Degraded, "Disk güvenilirliğinin düştüğünü bildiriyor. Dosyalarını hemen yedekle."});
    if (warnings.contains("spare") || (spare && spareLimit && *spare < *spareLimit))
        out.append({SsdProblem::Spare, "Diskin yedek alanı bitmek üzere. Dosyalarını yedekle, diski değiştirmeyi planla."});
    if (mediaErrors > 0)
        out.append({SsdProblem::Errors, QString("Disk %1 veri hatası kaydetti. Önemli dosyalarının yedeği olsun.").arg(mediaErrors)});
    if (used >= 100)
        out.append({SsdProblem::Worn, "Disk üreticinin öngördüğü ömrü doldurdu. Çalışmaya devam edebilir ama yedeksiz kullanma."});
    if (warnings.contains("temperature"))
        out.append({SsdProblem::Hot, "Disk çok ısındı, kendini korumak için yavaşlayabilir."});
    return out;
}

std::optional<SsdHealth> readSsdHealth(const QVariantMap &a, const QVariantMap &p)
{
    const auto used = number(a, "percent_used");
    if (!used)
        return std::nullopt;
    SsdHealth h;
    h.used = *used;
    h.spare = number(a, "avail_spare");
    h.spareLimit = number(a, "spare_thresh");
    h.temp = celsius(p, "SmartTemperature");
    h.warnTemp = celsius(a, "wctemp");
    h.written = a["total_data_written"].toLongLong();
    h.read = a["total_data_read"].toLongLong();
    h.hours = p["SmartPowerOnHours"].toLongLong();
    h.starts = a["power_cycles"].toLongLong();
    h.unsafeShutdowns = a["unsafe_shutdowns"].toLongLong();
    h.mediaErrors = a["media_errors"].toLongLong();
    h.hotMinutes = a["warning_temp_time"].toLongLong() + a["critical_temp_time"].toLongLong();
    h.warnings = p["SmartCriticalWarning"].toStringList();
    return h;
}
