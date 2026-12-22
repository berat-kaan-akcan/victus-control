#include "memorylimits.h"
#include "sysfs.h"

#include <QDir>
#include <QRegularExpression>
#include <QSaveFile>
#include <algorithm>

namespace {

const QString kFile = QStringLiteral("50-victus-kontrol.conf");
const QByteArray kNameTag = "# Victus Kontrol: ";
constexpr qint64 kQuietMs = 5 * 60 * 1000;

std::optional<MemoryLimit> readFile(const QString &path)
{
    MemoryLimit limit;
    const QByteArrayList lines = slurp(path).split('\n');
    for (const QByteArray &line : lines) {
        if (line.startsWith(kNameTag))
            limit.name = QString::fromUtf8(line.mid(kNameTag.size()));
        else if (line.startsWith("MemoryHigh=") && line.endsWith('M'))
            limit.mb = line.sliced(11).chopped(1).toInt();
    }
    return limit.name.isEmpty() || limit.mb <= 0 ? std::nullopt : std::optional(limit);
}

QStringList dropIns(const QString &unitDir)
{
    return QDir(unitDir).entryList({"*.d"}, QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
}

} // namespace

QString limitDropIn(const QString &unit)
{
    static const QRegularExpression scope("^(.+-)\\d+\\.scope$"), instance("^([^@]+@).+\\.service$");
    if (const auto m = scope.match(unit); m.hasMatch())
        return m.captured(1) + ".scope.d";
    if (const auto m = instance.match(unit); m.hasMatch())
        return m.captured(1) + ".service.d";
    return unit + ".d";
}

QList<MemoryLimit> readMemoryLimits(const QString &unitDir)
{
    QList<MemoryLimit> out;
    for (const QString &dir : dropIns(unitDir)) {
        const auto limit = readFile(unitDir + '/' + dir + '/' + kFile);
        if (limit && std::none_of(out.cbegin(), out.cend(), [&](auto &l) { return l.name == limit->name; }))
            out.append(*limit);
    }
    return out;
}

QString writeMemoryLimit(const QString &unitDir, const QString &name, const QStringList &units, int mb)
{
    // systemd also ends lines at \r and \0, so a forged name could add directives of its own.
    if (name.isEmpty() || std::any_of(name.cbegin(), name.cend(), [](QChar c) { return c.category() == QChar::Other_Control; }))
        return QStringLiteral("invalid name");
    QStringList dirs;
    for (const QString &dir : dropIns(unitDir)) {
        const auto limit = readFile(unitDir + '/' + dir + '/' + kFile);
        if (limit && limit->name == name)
            dirs.append(dir);
    }
    if (mb <= 0) {
        for (const QString &dir : std::as_const(dirs)) {
            if (!QFile::remove(unitDir + '/' + dir + '/' + kFile))
                return QStringLiteral("could not remove ") + dir;
            QDir(unitDir).rmdir(dir); // stays when it holds someone else's files
        }
        return {};
    }
    for (const QString &unit : units)
        dirs.append(limitDropIn(unit));
    dirs.removeDuplicates();
    if (dirs.isEmpty())
        return QStringLiteral("application not found");
    for (const QString &dir : std::as_const(dirs)) {
        QDir().mkpath(unitDir + '/' + dir);
        QSaveFile f(unitDir + '/' + dir + '/' + kFile);
        const QByteArray section = dir.endsWith(".scope.d") ? "[Scope]" : "[Service]";
        const QByteArray text = kNameTag + name.toUtf8() + '\n' + section + "\nMemoryHigh="
            + QByteArray::number(std::max(mb, kMinLimitMb)) + "M\n";
        if (!f.open(QIODevice::WriteOnly) || f.write(text) != text.size() || !f.commit())
            return QStringLiteral("could not write ") + dir;
    }
    return {};
}

qint64 compressMemory(const AppMemory &app, qint64 mb)
{
    const auto current = [](const QString &dir) { return slurp(dir + "/memory.current").toLongLong(); };
    qint64 total = 0, freed = 0;
    for (const QString &dir : app.dirs)
        total += current(dir);
    if (total <= 0)
        return 0;
    for (const QString &dir : app.dirs) {
        const qint64 before = current(dir);
        // The write fails when the kernel finds less than asked for; what it did find still counts.
        spit(dir + "/memory.reclaim", QByteArray::number(qint64(double(mb) * (1 << 20) * before / total)));
        freed += std::max<qint64>(0, before - current(dir));
    }
    return freed >> 20;
}

void compressToLimit(const AppMemory &app, int limitMb)
{
    for (const QString &dir : app.dirs) {
        const qint64 mb = slurp(dir + "/memory.current").toLongLong() >> 20;
        if (mb > limitMb)
            compressMemory({app.name, mb, 0, {dir}}, mb - limitMb);
    }
}

bool PressurePolicy::alarm(std::optional<double> someAvg10, qint64 nowMs)
{
    if (!someAvg10 || *someAvg10 < m_threshold || (m_lastAlarm && nowMs - *m_lastAlarm < kQuietMs))
        return false;
    m_lastAlarm = nowMs;
    return true;
}

std::optional<double> readMemoryPressure(const QString &root)
{
    static const QRegularExpression some("^some avg10=([\\d.]+)");
    const auto m = some.match(QString::fromLatin1(slurp(root + "/proc/pressure/memory")));
    return m.hasMatch() ? std::optional(m.captured(1).toDouble()) : std::nullopt;
}
