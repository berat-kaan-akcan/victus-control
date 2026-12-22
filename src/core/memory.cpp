#include "memory.h"

#include <QDirIterator>
#include <QFile>
#include <QHash>
#include <QRegularExpression>
#include <algorithm>

namespace {

std::optional<qint64> readBytes(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return std::nullopt;
    bool ok = false;
    const qint64 v = f.readAll().trimmed().toLongLong(&ok);
    return ok ? std::optional(v) : std::nullopt;
}

// The human-readable name from the application's .desktop file, or the id itself.
QString desktopName(const QString &root, const QString &id)
{
    for (const QString &dir : {root + "/usr/share/applications/",
                               root + "/var/lib/flatpak/exports/share/applications/",
                               root + QDir::homePath() + "/.local/share/applications/"}) {
        QFile f(dir + id + ".desktop");
        if (!f.open(QIODevice::ReadOnly))
            continue;
        bool inEntry = false;
        for (const QByteArray &line : f.readAll().split('\n')) {
            if (line.startsWith('['))
                inEntry = line.trimmed() == "[Desktop Entry]";
            else if (inEntry && line.startsWith("Name="))
                return QString::fromUtf8(line.mid(5)).trimmed();
        }
    }
    return id;
}

} // namespace

std::optional<MemInfo> readMemInfo(const QString &root)
{
    QFile f(root + "/proc/meminfo");
    if (!f.open(QIODevice::ReadOnly))
        return std::nullopt;
    QHash<QByteArray, qint64> kb;
    for (const QByteArray &line : f.readAll().split('\n')) {
        const int colon = line.indexOf(':');
        if (colon > 0)
            kb.insert(line.left(colon), line.mid(colon + 1).trimmed().split(' ').first().toLongLong());
    }
    if (!kb.contains("MemTotal") || !kb.contains("MemAvailable"))
        return std::nullopt;
    return MemInfo{kb["MemTotal"] / 1024, kb["MemAvailable"] / 1024,
                   (kb.value("SwapTotal") - kb.value("SwapFree")) / 1024};
}

QString appNameFromUnit(const QString &unit)
{
    QString n = unit;
    n.remove(QRegularExpression("\\.(scope|service)$"));
    n.remove(QRegularExpression("@.*$"));
    if (n.startsWith("app-")) {
        n.remove(0, 4);
        n.remove(QRegularExpression("^flatpak-"));
        n.remove(QRegularExpression("-\\d+$"));
    }
    n.remove(QRegularExpression("^dbus-:[\\d.]+-"));
    // systemd escapes special characters as \xNN.
    static const QRegularExpression escape("\\\\x([0-9a-fA-F]{2})");
    for (auto m = escape.match(n); m.hasMatch(); m = escape.match(n))
        n.replace(m.capturedStart(), m.capturedLength(), QChar(m.captured(1).toInt(nullptr, 16)));
    n.remove(QRegularExpression("-autostart$"));
    return n;
}

QStringList AppMemory::units() const
{
    QStringList out;
    for (const QString &dir : dirs)
        out += dir.section('/', -1);
    return out;
}

QList<AppMemory> readApps(const QString &root, uint uid)
{
    const QString base = QStringLiteral("%1/sys/fs/cgroup/user.slice/user-%2.slice/user@%2.service/app.slice")
                             .arg(root).arg(uid);
    struct Use {
        qint64 ram = 0, swap = 0;
        QStringList dirs;
    };
    QHash<QString, Use> bytes;
    QDirIterator it(base, {"*.scope", "*.service"}, QDir::Dirs | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString dir = it.next();
        // A unit nested inside another unit is already counted by its parent.
        const QString parent = dir.mid(base.size(), dir.lastIndexOf(u'/') - base.size());
        if (parent.contains(".scope") || parent.contains(".service"))
            continue;
        const auto ram = readBytes(dir + "/memory.current");
        if (!ram)
            continue; // the application closed while we were scanning
        auto &b = bytes[desktopName(root, appNameFromUnit(it.fileName()))];
        b.dirs += dir;
        b.ram += *ram;
        b.swap += readBytes(dir + "/memory.swap.current").value_or(0);
    }
    QList<AppMemory> out;
    for (auto i = bytes.cbegin(); i != bytes.cend(); ++i)
        out.append({i.key(), i->ram / (1 << 20), i->swap / (1 << 20), i->dirs});
    std::sort(out.begin(), out.end(), [](const AppMemory &a, const AppMemory &b) {
        const qint64 ta = a.ramMb + a.swapMb, tb = b.ramMb + b.swapMb;
        return ta != tb ? ta > tb : a.name < b.name;
    });
    return out;
}
