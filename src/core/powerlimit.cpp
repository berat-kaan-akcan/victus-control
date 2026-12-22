#include "powerlimit.h"
#include "sysfs.h"

#include <QDir>
#include <QFileInfo>
#include <QSaveFile>

PowerLimit::PowerLimit(const QString &root, QString savePath)
    : m_savePath(std::move(savePath))
{
    const QDir base(root + "/sys/class/powercap");
    for (const QString &n : base.entryList({"intel-rapl*"}, QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
        if (slurp(base.filePath(n) + "/name") != "package-0")
            continue;
        // The lower of the two interfaces counts, and the firmware rewrites the other one on every mode change.
        if (m_zone.isEmpty() || n.startsWith("intel-rapl-mmio"))
            m_zone = base.filePath(n);
    }
}

bool PowerLimit::write(const QString &sustained, const QString &brief) const
{
    const QString first = m_zone + "/constraint_0_power_limit_uw", second = m_zone + "/constraint_1_power_limit_uw";
    return spit(first, sustained.toLatin1()) && spit(second, brief.toLatin1())
        && slurp(first) == sustained.toLatin1() && slurp(second) == brief.toLatin1();
}

QString PowerLimit::apply(std::optional<int> watts)
{
    if (!present())
        return {};
    if (!watts) {
        if (!QFile::exists(m_savePath))
            return {};
        const QStringList before = QString::fromLatin1(slurp(m_savePath)).split(u' ');
        if (before.size() != 2 || before[0].toLongLong() <= 0 || before[1].toLongLong() <= 0
            || !write(before[0], before[1]))
            return QStringLiteral("could not restore the processor's power limit");
        QFile::remove(m_savePath);
        return {};
    }
    const QByteArray first = slurp(m_zone + "/constraint_0_power_limit_uw");
    const QByteArray second = slurp(m_zone + "/constraint_1_power_limit_uw");
    const QString sustained = QString::number(*watts * 1'000'000LL);
    const QString brief = QString::number(*watts * 1'250'000LL); // short bursts keep the desktop quick
    if (first == sustained.toLatin1() && second == brief.toLatin1())
        return {};
    if (!QFile::exists(m_savePath)) {
        QDir().mkpath(QFileInfo(m_savePath).path());
        QSaveFile f(m_savePath);
        if (!f.open(QIODevice::WriteOnly) || f.write(first + ' ' + second) < 3 || !f.commit())
            return QStringLiteral("could not remember the processor's power limit");
    }
    return write(sustained, brief) ? QString() : QStringLiteral("the processor did not accept the power limit");
}
