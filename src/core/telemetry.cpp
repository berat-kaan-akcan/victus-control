#include "telemetry.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace {

QString readText(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(f.readAll()).trimmed();
}

std::optional<qint64> readNumber(const QString &path)
{
    bool ok = false;
    const qint64 v = readText(path).toLongLong(&ok);
    return ok ? std::optional(v) : std::nullopt;
}

std::optional<int> readInt(const QString &path)
{
    const auto v = readNumber(path);
    return v ? std::optional(int(*v)) : std::nullopt;
}

std::optional<double> readMilli(const QString &path)
{
    const auto v = readNumber(path);
    return v ? std::optional(*v / 1000.0) : std::nullopt;
}

std::optional<double> readMicro(const QString &path)
{
    const auto v = readNumber(path);
    return v ? std::optional(*v / 1e6) : std::nullopt;
}

QStringList subdirs(const QString &path)
{
    QStringList out;
    const QDir d(path);
    for (const QString &n : d.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        out << d.filePath(n);
    return out;
}

} // namespace

Telemetry::Telemetry(QString root) : m_root(std::move(root))
{
    if (!m_root.endsWith(u'/'))
        m_root += u'/';
}

QString Telemetry::nvidiaDevice() const
{
    for (const QString &dev : subdirs(m_root + "sys/bus/pci/devices")) {
        if (readText(dev + "/vendor") == "0x10de" && readText(dev + "/class").startsWith("0x03"))
            return dev;
    }
    return {};
}

bool Telemetry::gpuAsleep() const
{
    const QString dev = nvidiaDevice();
    return !dev.isEmpty() && readText(dev + "/power/runtime_status") == "suspended";
}

bool Telemetry::gpuAwake() const
{
    const QString dev = nvidiaDevice();
    return !dev.isEmpty() && readText(dev + "/power/runtime_status") == "active";
}

bool Telemetry::gpuHasScreen() const
{
    const QString dev = nvidiaDevice();
    if (dev.isEmpty())
        return false;
    for (const QString &card : subdirs(dev + "/drm")) {
        for (const QString &port : subdirs(card)) {
            if (readText(port + "/status") == "connected")
                return true;
        }
    }
    return false;
}

std::optional<double> Telemetry::cpuTemp() const
{
    // hwmon numbers change between boots, so sensors are matched by name.
    for (const QString &h : subdirs(m_root + "sys/class/hwmon")) {
        if (readText(h + "/name") != "coretemp")
            continue;
        for (const QString &label : QDir(h).entryList({"temp*_label"}, QDir::Files)) {
            if (readText(h + '/' + label) == "Package id 0")
                return readMilli(h + '/' + QString(label).replace("_label", "_input"));
        }
    }
    return std::nullopt;
}

QList<double> Telemetry::ramTemps() const
{
    QMap<QString, double> modules;
    for (const QString &h : subdirs(m_root + "sys/class/hwmon")) {
        if (readText(h + "/name") != "spd5118")
            continue;
        if (const auto temp = readMilli(h + "/temp1_input"))
            modules[QFileInfo(h + "/device").symLinkTarget() + h] = *temp;
    }
    return modules.values();
}

std::optional<int> Telemetry::batteryPercent() const
{
    for (const QString &p : subdirs(m_root + "sys/class/power_supply")) {
        if (readText(p + "/type") == "Battery") {
            if (const auto percent = readInt(p + "/capacity"))
                return percent;
        }
    }
    return std::nullopt;
}

QString Telemetry::powerProfile() const
{
    return readText(m_root + "sys/firmware/acpi/platform_profile");
}

std::optional<bool> Telemetry::plugged() const
{
    std::optional<bool> plugged;
    const QDir supplies(m_root + "sys/class/power_supply");
    for (const QString &name : supplies.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString p = supplies.filePath(name), type = readText(p + "/type");
        if (type != "Mains" && type != "USB")
            continue;
        if (const auto online = readInt(p + "/online"))
            plugged = plugged.value_or(false) || *online == 1;
    }
    return plugged;
}

Snapshot Telemetry::read()
{
    Snapshot s;
    s.plugged = plugged();
    s.cpuTemp = cpuTemp();

    for (const QString &h : subdirs(m_root + "sys/class/hwmon")) {
        const QString name = readText(h + "/name");
        if (name == "hp") {
            s.fan1Rpm = readInt(h + "/fan1_input");
            s.fan2Rpm = readInt(h + "/fan2_input");
        } else if (name == "nvme" && !s.nvmeTemp) {
            s.nvmeTemp = readMilli(h + "/temp1_input");
        }
    }

    for (const QString &p : subdirs(m_root + "sys/class/power_supply")) {
        const QString type = readText(p + "/type");
        if (type != "Battery" || s.batteryPercent)
            continue;
        s.batteryPercent = readInt(p + "/capacity");
        s.batteryName = QFileInfo(p).fileName();
        s.batteryStatus = readText(p + "/status");
        s.batteryWatts = readMicro(p + "/power_now");
        s.batteryWh = readMicro(p + "/energy_now");
        s.batteryFullWh = readMicro(p + "/energy_full");
        s.batteryDesignWh = readMicro(p + "/energy_full_design");
        if (s.batteryFullWh && s.batteryDesignWh && *s.batteryDesignWh > 0)
            s.batteryHealth = 100.0 * *s.batteryFullWh / *s.batteryDesignWh;
    }

    const QString rapl = m_root + "sys/class/powercap/intel-rapl:0/";
    const auto energy = readNumber(rapl + "energy_uj");
    const auto range = readNumber(rapl + "max_energy_range_uj");
    if (energy && range) {
        if (m_lastEnergy)
            s.cpuWatts = wattsFromEnergy(*m_lastEnergy, quint64(*energy), quint64(*range),
                                         m_energyClock.nsecsElapsed() / 1e9);
        m_lastEnergy = quint64(*energy);
        m_energyClock.restart();
    }

    // First line of /proc/stat: user nice system idle iowait irq softirq steal ...
    const QStringList stat = readText(m_root + "proc/stat").section(u'\n', 0, 0).split(u' ', Qt::SkipEmptyParts);
    if (stat.size() >= 9 && stat[0] == "cpu") {
        quint64 total = 0;
        for (int i = 1; i <= 8; ++i)
            total += stat[i].toULongLong();
        const quint64 busy = total - stat[4].toULongLong() - stat[5].toULongLong();
        if (m_cpuTotal && total > m_cpuTotal && busy >= m_cpuBusy)
            s.cpuUsage = 100.0 * (busy - m_cpuBusy) / (total - m_cpuTotal);
        m_cpuBusy = busy;
        m_cpuTotal = total;
    }

    s.powerProfile = powerProfile();
    s.muxMode = readInt(m_root + "sys/devices/platform/hp-wmi/gpu_mux_mode");
    s.boardName = readText(m_root + "sys/class/dmi/id/board_name");
    s.gpuAsleep = gpuAsleep();
    return s;
}

GpuReading parseNvidiaSmi(const QByteArray &csv)
{
    GpuReading g;
    const QList<QByteArray> f = csv.trimmed().split(',');
    if (f.size() != 6)
        return g;
    const auto number = [&](int i, double min, double max) -> std::optional<double> {
        bool ok = false;
        const double v = f[i].trimmed().toDouble(&ok);
        return ok && v >= min && v <= max ? std::optional(v) : std::nullopt;
    };
    const auto whole = [&](int i, double max) -> std::optional<int> {
        const auto v = number(i, 0, max);
        return v ? std::optional(int(*v)) : std::nullopt;
    };
    // The first reading after the GPU wakes up can be nonsense (e.g. 590 W on a 120 W part).
    g.temp = number(0, 1, 120);
    g.watts = number(1, 0, 150);
    g.util = whole(2, 100);
    g.mhz = whole(3, 5000);
    g.memUsed = whole(4, 1 << 20);
    g.memTotal = whole(5, 1 << 20);
    return g;
}

int gpuPollIntervalMs(const GpuReading &last, int idleMs)
{
    return last.util.value_or(0) > 0 ? 2000 : idleMs;
}

std::optional<double> wattsFromEnergy(quint64 prevUj, quint64 nowUj, quint64 maxUj, double seconds)
{
    if (seconds <= 0)
        return std::nullopt;
    const quint64 used = nowUj >= prevUj ? nowUj - prevUj : maxUj - prevUj + nowUj;
    return used / 1e6 / seconds;
}
