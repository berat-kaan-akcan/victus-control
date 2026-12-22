#include "backend.h"
#include "memorylimits.h"
#include "profiles.h"
#include "sourcemodes.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QGuiApplication>
#include <QJsonObject>
#include <QScreen>
#include <QStandardPaths>
#include <QSysInfo>
#include <QThreadPool>
#include <algorithm>
#include <memory>
#include <unistd.h>

namespace {

constexpr int kSampleMs = 2000;
constexpr int kHistory = 60;
constexpr int kBatteryHistoryMs = 60000;
constexpr int kDisksMs = 300000;
constexpr qint64 kDay = 24 * 3600;
constexpr int kSmallAppMb = 20; // not worth a row
const QString kService = QStringLiteral("org.victuskontrol.Daemon");

QDBusMessage daemonCall(const QString &method)
{
    return QDBusMessage::createMethodCall(kService, "/org/victuskontrol/Daemon", "org.victuskontrol.Daemon1", method);
}

QDBusMessage watcherCall(const QString &method)
{
    return QDBusMessage::createMethodCall("org.victuskontrol.Agent", "/org/victuskontrol/Agent",
                                          "org.victuskontrol.Agent1", method);
}

QDBusMessage systemdCall(const QString &method)
{
    return QDBusMessage::createMethodCall("org.freedesktop.systemd1", "/org/freedesktop/systemd1",
                                          "org.freedesktop.systemd1.Manager", method);
}

void switchUnit(const QString &unit, bool on)
{
    QDBusMessage call = systemdCall(on ? "StartUnit" : "StopUnit");
    call << unit << "replace";
    QDBusConnection::sessionBus().asyncCall(call);
}

template<typename T>
void put(QVariantMap &m, const char *key, const std::optional<T> &v)
{
    if (v)
        m.insert(QString::fromLatin1(key), QVariant::fromValue(*v));
}

template<typename T>
void remember(QVariantList &history, const std::optional<T> &v)
{
    history.append(v ? QVariant(double(*v)) : QVariant());
    if (history.size() > kHistory)
        history.removeFirst();
}

QString readLine(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readLine()).trimmed() : QString();
}

QVariantList curveToVariant(const QList<CurvePoint> &c)
{
    QVariantList out;
    for (const CurvePoint &p : c)
        out.append(QVariantMap{{"temp", p.temp}, {"percent", p.percent}});
    return out;
}

// Where the desktop entries are: the user's own and the desktop's icons, then the system's.
IntelApps::Places entryPlaces()
{
    IntelApps::Places p;
    const QString own = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    p.own = {own + "/applications", QStandardPaths::writableLocation(QStandardPaths::DesktopLocation)};
    for (const QString &dir : QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation))
        if (dir != own)
            p.system += dir + "/applications";
    return p;
}

QString shortTime(qint64 seconds)
{
    return seconds < 60 ? QString("%1 sn").arg(std::max<qint64>(0, seconds)) : durationText(int(seconds / 60));
}

QVariantList pointsToVariant(const QList<HistoryPoint> &points)
{
    QVariantList out;
    for (const HistoryPoint &p : points)
        out.append(QVariantMap{{"t", p.time}, {"v", p.value}});
    return out;
}

QVariantList profilesToVariant(const QList<Profile> &profiles)
{
    QVariantList out;
    for (const Profile &p : profiles)
        out.append(QVariantMap{{"name", p.name}, {"power", p.power}, {"fan", p.fan}, {"fanRpm", p.fanRpm}, {"light", p.light},
                               {"brightness", p.brightness}, {"color", p.color}, {"effect", p.effect}, {"watts", p.watts}});
    return out;
}

} // namespace

Backend::Backend(QObject *parent)
    : QObject(parent)
    , m_settingsPath(QStandardPaths::writableLocation(QStandardPaths::ConfigLocation)
                     + "/victus-kontrol/settings.json")
    , m_intel(entryPlaces())
{
    m_settings = loadSettings(m_settingsPath);
    connect(this, &Backend::settingsChanged, this, &Backend::activeProfileChanged);
    connect(this, &Backend::sampled, this, &Backend::activeProfileChanged); // the power mode may have changed
    QDir().mkpath(QFileInfo(m_settingsPath).path());
    m_files.addPath(QFileInfo(m_settingsPath).path());
    connect(&m_files, &QFileSystemWatcher::directoryChanged, this, &Backend::followFile);
    if (!QStandardPaths::findExecutable("kwriteconfig6").isEmpty())
        m_powerdevilrc = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + "/powerdevilrc";
    m_timer.setInterval(kSampleMs);
    connect(&m_timer, &QTimer::timeout, this, &Backend::sample);
    connect(&m_smi, &QProcess::finished, this, [this](int code) {
        m_gpu = code == 0 ? parseNvidiaSmi(m_smi.readAllStandardOutput()) : GpuReading();
    });
    // Dragging a control produces many changes; send only the last one.
    m_sendTimer.setSingleShot(true);
    m_sendTimer.setInterval(200);
    connect(&m_sendTimer, &QTimer::timeout, this, &Backend::sendSettings);
    // Stepping through values must not make systemd reload each time.
    m_limitTimer.setSingleShot(true);
    m_limitTimer.setInterval(600);
    connect(&m_limitTimer, &QTimer::timeout, this, &Backend::applyMemoryLimits);
    m_unitDir = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + "/systemd/user";
    switchWatcher();
    switchUnit("victus-tray.service", m_settings.trayIcon);
    readVersions();
    m_intel.refresh();
    setActive(true);
}

void Backend::setActive(bool on)
{
    if (on == m_timer.isActive())
        return;
    if (on) {
        m_battery = {}; // the window was closed; what was used before says little
        m_sinceBatteryHistory.invalidate();
        sample();
        m_timer.start();
    } else {
        m_timer.stop();
    }
    Q_EMIT activeChanged();
}

void Backend::pollGpu()
{
    if (m_smi.state() != QProcess::NotRunning)
        return;
    if (m_sinceGpuPoll.isValid() && m_sinceGpuPoll.elapsed() < gpuPollIntervalMs(m_gpu))
        return;
    m_sinceGpuPoll.start();
    m_smi.start("nvidia-smi", {"--query-gpu=temperature.gpu,power.draw,utilization.gpu,clocks.gr,"
                               "memory.used,memory.total",
                               "--format=csv,noheader,nounits"});
}

void Backend::sample()
{
    const Snapshot s = m_last = m_telemetry.read();
    m_battery.read(s, m_sinceSample.isValid() ? m_sinceSample.elapsed() / 1000.0 : 0);
    m_sinceSample.start();
    if (!m_battery.watts())
        m_battery.expect(m_typicalWatts); // just unplugged
    if (s.gpuAsleep) {
        m_gpu = GpuReading();
        m_sinceGpuPoll.invalidate(); // measure right away once something wakes it
    } else {
        pollGpu();
    }

    m_now.clear();
    put(m_now, "cpuTemp", s.cpuTemp);
    put(m_now, "cpuWatts", s.cpuWatts);
    put(m_now, "cpuUsage", s.cpuUsage);
    put(m_now, "plugged", s.plugged);
    put(m_now, "nvmeTemp", s.nvmeTemp);
    const QList<double> ram = m_telemetry.ramTemps();
    if (!ram.isEmpty()) {
        m_now["ramTemp"] = *std::max_element(ram.cbegin(), ram.cend());
        m_now["ramTemps"] = QVariant::fromValue(ram);
    }
    put(m_now, "fan1", s.fan1Rpm);
    put(m_now, "fan2", s.fan2Rpm);
    describeBattery();
    put(m_now, "gpuTemp", m_gpu.temp);
    put(m_now, "gpuWatts", m_gpu.watts);
    put(m_now, "gpuUtil", m_gpu.util);
    put(m_now, "gpuMhz", m_gpu.mhz);
    put(m_now, "gpuMemUsed", m_gpu.memUsed);
    put(m_now, "gpuMemTotal", m_gpu.memTotal);
    m_now["gpuAsleep"] = s.gpuAsleep;
    m_now["powerProfile"] = s.powerProfile;
    m_now["supported"] = s.boardName == "8BBE";

    if (const auto mem = readMemInfo("/")) {
        m_now["memTotal"] = mem->totalMb;
        m_now["memFree"] = mem->freeMb;
        m_now["memCache"] = mem->cacheMb;
        m_now["memUsed"] = mem->totalMb - mem->availableMb;
        m_now["swapUsed"] = mem->swapUsedMb;
    }
    readMemory();

    if (!m_sinceBatteryHistory.isValid() || m_sinceBatteryHistory.elapsed() >= kBatteryHistoryMs)
        readBatteryHistory();
    if (!m_sinceDisks.isValid() || m_sinceDisks.elapsed() >= kDisksMs)
        readDisks();
    refreshService();
    refreshGame();
    readModes(); // System Settings can change these too
    remember(m_cpuHistory, s.cpuTemp);
    remember(m_gpuHistory, m_gpu.temp);
    Q_EMIT sampled();
}

void Backend::setRoot(const QString &root)
{
    m_telemetry = Telemetry(root);
    m_battery = {};
    m_sinceBatteryHistory.invalidate();
    sample();
}

void Backend::describeBattery()
{
    const Snapshot &s = m_last;
    put(m_now, "batteryPercent", s.batteryPercent);
    put(m_now, "batteryHealth", s.batteryHealth);
    put(m_now, "batteryFullWh", s.batteryFullWh);
    put(m_now, "batteryDesignWh", s.batteryDesignWh);
    put(m_now, "batteryWatts", m_battery.watts());
    put(m_now, "batteryTypicalWatts", m_typicalWatts);
    m_now["batteryStatus"] = s.batteryStatus;
    if (const auto minutes = m_battery.minutes(m_settings.chargeLimitEnabled ? m_settings.chargeStop : 100))
        m_now["batteryTime"] = durationText(*minutes);
    if (const auto minutes = minutesFor(s.batteryWh.value_or(0), m_typicalWatts))
        m_now["batteryTypicalTime"] = durationText(*minutes);
}

void Backend::askUPower(const QString &kind, std::function<void(const QList<HistoryPoint> &)> then)
{
    QDBusMessage call = QDBusMessage::createMethodCall("org.freedesktop.UPower",
        "/org/freedesktop/UPower/devices/battery_" + m_last.batteryName, "org.freedesktop.UPower.Device", "GetHistory");
    // One day more than is shown, to know the value at the edge. So many points that UPower does not thin them out.
    call << kind << uint(8 * kDay) << uint(100000);
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(call), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [w, then = std::move(then)] {
        w->deleteLater();
        QList<HistoryPoint> points;
        const QVariant answer = w->isError() ? QVariant() : w->reply().arguments().value(0);
        if (answer.canConvert<QDBusArgument>() && w->reply().signature() == "a(udu)") {
            const auto list = answer.value<QDBusArgument>();
            list.beginArray();
            while (!list.atEnd()) {
                uint time = 0, state = 0;
                double value = 0;
                list.beginStructure();
                list >> time >> value >> state;
                list.endStructure();
                points.append({time, value, state});
            }
            list.endArray();
        }
        then(points);
    });
}

// UPower remembers about a week, so there is something to show from the first start on.
void Backend::readBatteryHistory()
{
    m_sinceBatteryHistory.start();
    readBatteryHealth();
    if (m_last.batteryName.isEmpty())
        return;
    askUPower("rate", [this](const QList<HistoryPoint> &points) {
        const qint64 now = QDateTime::currentSecsSinceEpoch();
        m_typicalWatts = averageWatts(points, now - 7 * kDay, now, 600);
        const auto lately = averageWatts(points, now - 600, now, 180);
        m_battery.expect(lately ? lately : m_typicalWatts);
        describeBattery();
        Q_EMIT sampled();
    });
    askUPower("charge", [this](const QList<HistoryPoint> &points) {
        const qint64 now = QDateTime::currentSecsSinceEpoch();
        m_batteryHistory["now"] = now;
        m_batteryHistory["day"] = pointsToVariant(cropped(points, now - kDay, now));
        m_batteryHistory["week"] = pointsToVariant(cropped(points, now - 7 * kDay, now));
        Q_EMIT batteryHistoryChanged();
    });
}

// UDisks may read the disk's own records, so this needs no rights of ours. It refreshes them every ten minutes.
void Backend::readDisks()
{
    m_sinceDisks.start();
    using Interfaces = QMap<QString, QVariantMap>;
    static const QString service = "org.freedesktop.UDisks2", controller = service + ".NVMe.Controller";
    const auto finish = [this](const QVariantList &disks) {
        m_disks = disks;
        m_disksRead = true;
        Q_EMIT disksChanged();
    };
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(QDBusMessage::createMethodCall(
        service, "/org/freedesktop/UDisks2", "org.freedesktop.DBus.ObjectManager", "GetManagedObjects")), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, finish] {
        w->deleteLater();
        QMap<QDBusObjectPath, Interfaces> objects;
        if (!w->isError() && w->reply().signature() == "a{oa{sa{sv}}}")
            w->reply().arguments().at(0).value<QDBusArgument>() >> objects;
        objects.removeIf([](const auto &o) { return !o.value().contains(controller); });
        if (objects.isEmpty())
            return finish({});
        // The answers may come in any order; the disks keep theirs.
        auto found = std::make_shared<QMap<QString, QVariant>>();
        auto waiting = std::make_shared<qsizetype>(objects.size());
        for (auto o = objects.cbegin(); o != objects.cend(); ++o) {
            QDBusMessage call = QDBusMessage::createMethodCall(service, o.key().path(), controller, "SmartGetAttributes");
            call << QVariantMap();
            auto *answer = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(call), this);
            connect(answer, &QDBusPendingCallWatcher::finished, this,
                    [answer, finish, found, waiting, path = o.key().path(), drive = o.value().value(service + ".Drive"), properties = o.value().value(controller)] {
                answer->deleteLater();
                const QDBusPendingReply<QVariantMap> reply = *answer;
                if (const auto h = reply.isError() ? std::nullopt : readSsdHealth(reply.value(), properties)) {
                    QVariantMap m{{"model", drive["Model"].toString().replace('-', ' ')}, {"firmware", drive["Revision"]},
                                  {"size", drive["Size"].toDouble()}, {"health", h->percent()}, {"used", h->used}, {"problem", h->problem()},
                                  {"written", double(h->written)}, {"read", double(h->read)}, {"hours", double(h->hours)},
                                  {"starts", double(h->starts)}, {"unsafeShutdowns", double(h->unsafeShutdowns)},
                                  {"mediaErrors", double(h->mediaErrors)}, {"hotMinutes", double(h->hotMinutes)}};
                    put(m, "spare", h->spare);
                    put(m, "spareLimit", h->spareLimit);
                    put(m, "temp", h->temp);
                    put(m, "warnTemp", h->warnTemp);
                    if (const auto left = h->hoursLeft())
                        m["hoursLeft"] = double(*left);
                    found->insert(path, m);
                }
                if (--*waiting == 0)
                    finish(found->values());
            });
        }
    });
}

void Backend::readBatteryHealth()
{
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(daemonCall("BatteryHealth")), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
        const QDBusPendingReply<QString> reply = *w;
        w->deleteLater();
        if (reply.isError())
            return;
        QVariantList days;
        for (const QJsonValue &v : QJsonDocument::fromJson(reply.value().toUtf8()).array())
            days.append(QVariantMap{{"t", QDate::fromString(v["day"].toString(), Qt::ISODate).startOfDay().toSecsSinceEpoch()},
                                    {"v", v["percent"].toDouble()}});
        m_batteryHistory["health"] = days;
        Q_EMIT batteryHistoryChanged();
    });
}

void Backend::refreshGpuUse()
{
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(daemonCall("GraphicsUse")), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
        const QDBusPendingReply<QString> reply = *w;
        w->deleteLater();
        readGpuUse(reply.isError() ? QByteArray() : reply.value().toUtf8());
    });
}

void Backend::readIntelApps(const QVariantList &holders)
{
    m_intelList.clear();
    const QList<IntelApp> chosen = m_intel.chosen();
    if (chosen.isEmpty())
        return;
    const QList<AppMemory> running = readApps("/", getuid());
    for (const IntelApp &a : chosen) {
        // Whoever still has the NVIDIA card open was certainly started before.
        bool restart = std::any_of(holders.cbegin(), holders.cend(), [&](auto &h) { return appNameFromUnit(h.toMap()["unit"].toString()) == a.id; });
        QList<QByteArray> environments;
        for (const AppMemory &app : running) {
            for (const QString &dir : app.dirs) {
                if (appNameFromUnit(dir.section('/', -1)) != a.id)
                    continue;
                QFile processes(dir + "/cgroup.procs");
                if (!processes.open(QIODevice::ReadOnly))
                    continue;
                for (const QByteArray &pid : processes.readAll().split('\n')) {
                    QFile environment("/proc/" + pid + "/environ");
                    if (!pid.isEmpty() && environment.open(QIODevice::ReadOnly))
                        environments += environment.readAll();
                }
            }
        }
        restart |= IntelApps::startedBefore(environments);
        m_intelList.append(QVariantMap{{"id", a.id}, {"name", a.name}, {"restart", restart}});
    }
}

void Backend::useIntel(const QString &id, bool on)
{
    const QString problem = m_intel.choose(id, on);
    setError(problem.isEmpty() ? QString() : tr("Ekran kartı seçimi kaydedilemedi: %1").arg(problem));
    readGpuUse(m_gpuJson);
}

void Backend::readGpuUse(const QByteArray &json)
{
    m_gpuJson = json;
    const QVariantList before = m_intelList;
    QVariantMap use = QJsonDocument::fromJson(json).object().toVariantMap();
    readIntelApps(use["holders"].toList());
    // The service runs as root and cannot see the applications in a home directory, so names are looked up here.
    const auto named = [this](const QVariant &v) {
        QVariantMap m = v.toMap();
        const QString unit = m["unit"].toString(), program = m["program"].toString();
        const bool app = unit.startsWith("app-");
        const QString title = app ? appTitle("/", unit) : program;
        m["system"] = !app;
        const QString id = app ? appNameFromUnit(unit) : QString();
        const bool chosen = std::any_of(m_intelList.cbegin(), m_intelList.cend(), [&](auto &a) { return a.toMap()["id"] == id; });
        m["intel"] = chosen;
        m["id"] = app && (chosen || m_intel.offered(id)) ? id : QString(); // empty: cannot be changed
        m["name"] = program.isEmpty() ? tr("Belli değil") : unit == "other" ? tr("Başka bir kullanıcının programı")
            : title.contains(program, Qt::CaseInsensitive) ? title : QString("%1 (%2)").arg(title, program);
        m["time"] = shortTime(m["seconds"].toLongLong());
        return QVariant(m);
    };
    for (const char *list : {"wakers", "holders"}) {
        QVariantList out;
        for (const QVariant &v : use[list].toList())
            out += named(v);
        // The person's own applications first: those can be closed.
        if (QByteArray(list) == "holders")
            std::stable_partition(out.begin(), out.end(), [](const QVariant &v) { return !v.toMap()["system"].toBool(); });
        if (use.contains(list))
            use[list] = out;
    }
    if (use["present"].toBool()) {
        const qint64 awake = use["awakeSeconds"].toLongLong(), asleep = use["asleepSeconds"].toLongLong();
        if (awake + asleep > 0)
            use["awakeShare"] = qRound(100.0 * awake / (awake + asleep));
        use["awakeText"] = shortTime(awake);
        use["asleepText"] = shortTime(asleep);
        use["sinceText"] = shortTime(QDateTime::currentSecsSinceEpoch() - use["since"].toLongLong());
    }
    if (use == m_gpuUse && before == m_intelList)
        return;
    m_gpuUse = use;
    Q_EMIT gpuUseChanged();
}

void Backend::readMemory()
{
    QList<MemoryLimit> limits = readMemoryLimits(m_unitDir);
    m_apps.clear();
    m_units.clear();
    const auto add = [&](const QString &name, qint64 ram, qint64 swap, int limit, bool running) {
        m_apps.append(QVariantMap{{"name", name}, {"ram", ram}, {"swap", swap}, {"limit", limit}, {"running", running}});
    };
    for (const AppMemory &a : readApps("/", getuid())) {
        const auto limit = std::find_if(limits.begin(), limits.end(), [&](auto &l) { return l.name == a.name; });
        if (limit == limits.end() && (m_apps.size() >= 12 || a.ramMb + a.swapMb < kSmallAppMb))
            continue;
        m_units.insert(a.name, a.units());
        add(a.name, a.ramMb, a.swapMb, limit == limits.end() ? 0 : limit->mb, true);
        if (limit != limits.end())
            limits.erase(limit);
    }
    for (const MemoryLimit &l : std::as_const(limits)) // not running, but the limit waits for it
        add(l.name, 0, 0, l.mb, false);
}

void Backend::dropCaches()
{
    if (m_cleaning["busy"].toBool())
        return;
    const auto freeMb = [] { return readMemInfo("/").value_or(MemInfo()).freeMb; };
    m_cleaning = {{"busy", true}, {"before", freeMb()}};
    Q_EMIT cleaningChanged();
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(daemonCall("DropCaches")), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w, freeMb] {
        const QDBusPendingReply<QString> reply = *w;
        const QString problem = reply.isError() ? reply.error().message() : reply.value();
        w->deleteLater();
        setError(problem.isEmpty() ? QString() : tr("RAM temizlenemedi: %1").arg(problem));
        if (problem.isEmpty()) {
            m_cleaning["busy"] = false;
            m_cleaning["after"] = freeMb();
        } else {
            m_cleaning.clear();
        }
        Q_EMIT cleaningChanged();
        sample();
    });
}

void Backend::setMemoryLimit(const QString &app, int mb)
{
    const QString problem = writeMemoryLimit(m_unitDir, app, m_units.value(app), mb);
    setError(problem.isEmpty() ? QString() : tr("Bellek sınırı kaydedilemedi: %1").arg(problem));
    m_limitTimer.start();
    readMemory();
    Q_EMIT sampled();
}

void Backend::applyMemoryLimits()
{
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(systemdCall("Reload")), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
        const QDBusPendingReply<> reply = *w;
        w->deleteLater();
        if (reply.isError()) {
            setError(tr("Bellek sınırı uygulanamadı: %1").arg(reply.error().message()));
            return;
        }
        // Compress what is above the limit now, or the application would stall while it does so itself.
        QThreadPool::globalInstance()->start([limits = readMemoryLimits(m_unitDir)] {
            for (const AppMemory &a : readApps("/", getuid()))
                for (const MemoryLimit &l : limits)
                    if (l.name == a.name)
                        compressToLimit(a, l.mb);
        });
    });
}

// The watcher is a small process of its own, so it works while this window is closed.
void Backend::switchWatcher()
{
    switchUnit("victus-memory.service", watcherNeeded(m_settings));
}

void Backend::refreshGame()
{
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(watcherCall("Status")), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
        const QDBusPendingReply<QString> reply = *w;
        w->deleteLater();
        const QVariantMap game = reply.isError()
            ? QVariantMap() : QJsonDocument::fromJson(reply.value().toUtf8()).object().toVariantMap();
        if (game == m_game)
            return;
        m_game = game;
        Q_EMIT gameChanged();
    });
}

void Backend::countAsGame(const QString &app, const QString &answer)
{
    Settings s = m_settings;
    s.gameApps.removeAll(app);
    s.notGames.removeAll(app);
    if (answer == "yes")
        s.gameApps.append(app);
    else if (answer == "no")
        s.notGames.append(app);
    store(s);
}

void Backend::readVersions()
{
    m_versions["kernel"] = QSysInfo::kernelVersion();
    m_versions["nvidia"] = readLine("/sys/module/nvidia/version");
    m_versions["bios"] = readLine("/sys/class/dmi/id/bios_version");
    m_versions["biosDate"] = readLine("/sys/class/dmi/id/bios_date");
    m_versions["model"] = readLine("/sys/class/dmi/id/product_name");
    auto *pacman = new QProcess(this);
    connect(pacman, &QProcess::finished, this, [this, pacman] {
        m_versions["mesa"] = QString::fromUtf8(pacman->readAllStandardOutput()).section(' ', 1).trimmed();
        pacman->deleteLater();
        Q_EMIT versionsChanged();
    });
    pacman->start("pacman", {"-Q", "mesa"});
}

QVariantMap Backend::settings() const
{
    const Settings &s = m_settings;
    return {
        {"chargeLimitEnabled", s.chargeLimitEnabled},
        {"chargeStop", s.chargeStop},
        {"chargeStart", s.chargeStart},
        {"keyboardOn", s.keyboardOn},
        {"keyboardBrightness", s.keyboardBrightness},
        {"keyboardColor", s.keyboardColor},
        {"keyboardEffect", s.keyboardEffect},
        {"keyboardSpeed", s.keyboardSpeed},
        {"keyboardEffectOnBattery", s.keyboardEffectOnBattery},
        {"fanFailsafe", s.fanFailsafe},
        {"fanMode", s.fanMode},
        {"fixedRpm1", s.fixedRpm1},
        {"fixedRpm2", s.fixedRpm2},
        {"linkFans", s.linkFans},
        {"fanUnit", s.fanUnit},
        {"cpuMaxTemp", s.cpuMaxTemp},
        {"gpuMaxTemp", s.gpuMaxTemp},
        {"memoryPressureAction", s.memoryPressureAction},
        {"showDropCaches", s.showDropCaches},
        {"updateMode", s.updateMode},
        {"trayIcon", s.trayIcon},
        {"trayShows", s.trayShows},
        {"cpuLimit", s.cpuLimit},
        {"cpuWatts", s.cpuWatts},
        {"cpuWattsBattery", s.cpuWattsBattery},
        {"gpuLimit", s.gpuLimit},
        {"gpuMaxMhz", s.gpuMaxMhz},
        {"gameMode", s.gameMode},
        {"gamePerformance", s.gamePerformance},
        {"gameFan", s.gameFan},
        {"gameOnBattery", s.gameOnBattery},
        {"gameNotify", s.gameNotify},
        {"warnHot", s.warnHot},
        {"warnHotTemp", s.warnHotTemp},
        {"warnBattery", s.warnBattery},
        {"warnBatteryPercent", s.warnBatteryPercent},
        {"warnGpu", s.warnGpu},
        {"warnGpuMinutes", s.warnGpuMinutes},
        {"gameApps", s.gameApps},
        {"notGames", s.notGames},
        {"profiles", profilesToVariant(s.profiles)},
        {"fanCurve1", curveToVariant(s.fanCurve1)},
        {"fanCurve2", curveToVariant(s.fanCurve2)},
    };
}

QColor Backend::keyboardColorAt(double seconds)
{
    const QString effect = LightEffect::active(m_settings, m_now.value("plugged", true).toBool());
    const QVariant temp = m_now.value("cpuTemp");
    return QColor::fromRgb(m_effect.color(m_settings, effect, seconds,
                                          temp.isValid() ? std::optional(temp.toDouble()) : std::nullopt));
}

void Backend::set(const QString &key, const QVariant &value)
{
    Settings s = m_settings;
    if (key == "chargeLimitEnabled") s.chargeLimitEnabled = value.toBool();
    else if (key == "chargeStop") s.chargeStop = value.toInt();
    else if (key == "chargeStart") s.chargeStart = value.toInt();
    else if (key == "keyboardOn") s.keyboardOn = value.toBool();
    else if (key == "keyboardBrightness") s.keyboardBrightness = value.toInt();
    else if (key == "keyboardColor") s.keyboardColor = value.toString();
    else if (key == "keyboardEffect") s.keyboardEffect = value.toString();
    else if (key == "keyboardSpeed") s.keyboardSpeed = value.toString();
    else if (key == "keyboardEffectOnBattery") s.keyboardEffectOnBattery = value.toBool();
    else if (key == "fanFailsafe") s.fanFailsafe = value.toString();
    else if (key == "fanMode") s.fanMode = value.toString();
    else if (key == "linkFans") s.linkFans = value.toBool();
    else if (key == "fanUnit") s.fanUnit = value.toString();
    else if (key == "cpuMaxTemp") s.cpuMaxTemp = value.toInt();
    else if (key == "gpuMaxTemp") s.gpuMaxTemp = value.toInt();
    else if (key == "memoryPressureAction") s.memoryPressureAction = value.toString();
    else if (key == "showDropCaches") s.showDropCaches = value.toBool();
    else if (key == "updateMode") s.updateMode = value.toString();
    else if (key == "trayIcon") s.trayIcon = value.toBool();
    else if (key == "trayShows") s.trayShows = value.toString();
    else if (key == "cpuLimit") s.cpuLimit = value.toBool();
    else if (key == "cpuWatts") s.cpuWatts = value.toInt();
    else if (key == "cpuWattsBattery") s.cpuWattsBattery = value.toInt();
    else if (key == "gpuLimit") s.gpuLimit = value.toBool();
    else if (key == "gpuMaxMhz") s.gpuMaxMhz = value.toInt();
    else if (key == "gameMode") s.gameMode = value.toBool();
    else if (key == "gamePerformance") s.gamePerformance = value.toBool();
    else if (key == "gameFan") s.gameFan = value.toString();
    else if (key == "gameOnBattery") s.gameOnBattery = value.toBool();
    else if (key == "gameNotify") s.gameNotify = value.toBool();
    else if (key == "warnHot") s.warnHot = value.toBool();
    else if (key == "warnHotTemp") s.warnHotTemp = value.toInt();
    else if (key == "warnBattery") s.warnBattery = value.toBool();
    else if (key == "warnBatteryPercent") s.warnBatteryPercent = value.toInt();
    else if (key == "warnGpu") s.warnGpu = value.toBool();
    else if (key == "warnGpuMinutes") s.warnGpuMinutes = value.toInt();
    else {
        qWarning("Unknown setting: %s", qPrintable(key));
        return;
    }
    store(s);
    // Choosing a mode by hand during a game ends the game's own one.
    if (key == "fanMode")
        endGameFans();
}

void Backend::endGameFans()
{
    if (m_service["gameFans"].toString().isEmpty())
        return;
    QDBusMessage call = daemonCall("SetGameFans");
    call << QString();
    QDBusConnection::systemBus().asyncCall(call);
}

void Backend::followFile()
{
    // The icon beside the clock stores a profile it switches to. It also tells the service, so only the window has to follow.
    if (m_sendTimer.isActive() || !QFileInfo::exists(m_settingsPath))
        return;
    const Settings s = loadSettings(m_settingsPath);
    if (s == m_settings)
        return;
    m_settings = s;
    Q_EMIT settingsChanged();
}

int Backend::activeProfile() const
{
    return ::activeProfile(m_settings, powerProfile());
}

void Backend::applyProfile(int index)
{
    if (index < 0 || index >= m_settings.profiles.size())
        return;
    const Profile p = m_settings.profiles[index];
    store(withProfile(m_settings, p));
    if (!p.fan.isEmpty())
        endGameFans();
    if (!p.power.isEmpty() && p.power != powerProfile())
        setPowerProfile(p.power);
}

void Backend::setProfile(int index, const QString &key, const QVariant &value)
{
    if (index < 0 || index >= m_settings.profiles.size())
        return;
    const bool active = activeProfile() == index;
    Settings s = m_settings;
    Profile &p = s.profiles[index];
    if (key == "name") p.name = value.toString();
    else if (key == "power") p.power = value.toString();
    else if (key == "fan") p.fan = value.toString();
    else if (key == "fanRpm") p.fanRpm = value.toInt();
    else if (key == "light") p.light = value.toString();
    else if (key == "brightness") p.brightness = value.toInt();
    else if (key == "color") p.color = value.toString();
    else if (key == "effect") p.effect = value.toString();
    else if (key == "watts") p.watts = value.toInt();
    else {
        qWarning("Unknown profile setting: %s", qPrintable(key));
        return;
    }
    store(s);
    if (active)
        applyProfile(index);
}

int Backend::addProfile()
{
    Settings s = m_settings;
    if (s.profiles.size() >= kMaxProfiles)
        return -1;
    s.profiles.append(capturedProfile(tr("Profil %1").arg(s.profiles.size() + 1), s, powerProfile()));
    store(s);
    return m_settings.profiles.size() - 1;
}

void Backend::removeProfile(int index)
{
    if (index < 0 || index >= m_settings.profiles.size())
        return;
    Settings s = m_settings;
    s.profiles.removeAt(index);
    store(s);
}

void Backend::setFixedRpm(int fan, int rpm)
{
    Settings s = m_settings;
    if (fan == 1 || s.linkFans)
        s.fixedRpm1 = rpm;
    if (fan == 2 || s.linkFans)
        s.fixedRpm2 = rpm;
    store(s);
}

void Backend::setCurvePoint(int fan, int index, int percent)
{
    Settings s = m_settings;
    QList<CurvePoint> &c = fan == 2 ? s.fanCurve2 : s.fanCurve1;
    if (index < 0 || index >= c.size())
        return;
    c[index].percent = percent;
    store(s);
}

void Backend::store(const Settings &s)
{
    const Settings before = m_settings;
    m_settings = sanitized(s);
    m_saveError = saveSettings(m_settingsPath, m_settings)
        ? QString() : tr("Ayarlar kaydedilemedi: %1").arg(m_settingsPath);
    Q_EMIT settingsChanged();
    if (watcherNeeded(m_settings) != watcherNeeded(before))
        switchWatcher();
    if (m_settings.trayIcon != before.trayIcon)
        switchUnit("victus-tray.service", m_settings.trayIcon);
    const auto game = [](const Settings &v) {
        return std::tuple(v.gameMode, v.gamePerformance, v.gameFan, v.gameOnBattery, v.gameApps, v.notGames);
    };
    if (game(m_settings) != game(before)) {
        auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(watcherCall("Refresh")), this);
        connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
            w->deleteLater();
            refreshGame();
            refreshService();
        });
    }
    if (m_serviceRunning)
        m_sendTimer.start();
}

int Backend::refreshRate() const
{
    const QScreen *screen = QGuiApplication::primaryScreen();
    return screen ? qRound(screen->refreshRate()) : 0;
}

void Backend::setError(const QString &e)
{
    if (e == m_error)
        return;
    m_error = e;
    Q_EMIT errorChanged();
}

void Backend::sendSettings()
{
    QDBusMessage call = daemonCall("ApplySettings");
    call << QString::fromUtf8(settingsToJson(m_settings));
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(call), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
        const QDBusPendingReply<QString> reply = *w;
        const QString problem = reply.isError() ? reply.error().message() : reply.value();
        setError(problem.isEmpty() ? QString() : tr("Ayar uygulanamadı: %1").arg(problem));
        w->deleteLater();
        refreshService();
    });
}

void Backend::refreshService()
{
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(daemonCall("Status")), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
        const QDBusPendingReply<QString> reply = *w;
        w->deleteLater();
        const bool running = !reply.isError();
        const QVariantMap status = running
            ? QJsonDocument::fromJson(reply.value().toUtf8()).object().toVariantMap() : QVariantMap();
        // The service is the truth: opening the window must never change the fan mode, and the icon beside
        // the clock can change it while the window is open.
        const bool changedElsewhere = status["fanMode"] != m_service["fanMode"] && !m_sendTimer.isActive();
        if (running && (!m_serviceRunning || changedElsewhere) && status["fanMode"].toString() != m_settings.fanMode) {
            m_settings.fanMode = status["fanMode"].toString();
            m_settings = sanitized(m_settings);
            saveSettings(m_settingsPath, m_settings);
            Q_EMIT settingsChanged();
        }
        if (running && !m_serviceRunning)
            readBatteryHealth();
        if (running && !m_serviceRunning)
            m_sendTimer.start(); // hand over choices made while the service was not running
        if (running != m_serviceRunning || status != m_service) {
            m_serviceRunning = running;
            m_service = status;
            Q_EMIT serviceChanged();
        }
    });
}

void Backend::readModes()
{
    if (m_powerdevilrc.isEmpty())
        return;
    const SourceModes m = readSourceModes(m_powerdevilrc);
    const QVariantMap map{{"plugged", m.plugged}, {"battery", m.battery}, {"slowScreen", m.slowScreenOnBattery}};
    if (map == m_sourceModes)
        return;
    m_sourceModes = map;
    Q_EMIT sourceModesChanged();
}

void Backend::setSourceMode(const QString &source, const QString &mode)
{
    finishModeChange(writeSourceMode(m_powerdevilrc, source, mode));
}

void Backend::setSlowScreenOnBattery(bool on)
{
    finishModeChange(writeSlowScreenOnBattery(m_powerdevilrc, on));
}

void Backend::finishModeChange(const QString &problem)
{
    m_sourceModes.clear(); // force an update, so a control never shows a value that was not stored
    readModes();
    if (!problem.isEmpty()) {
        setError(tr("Mod ayarı kaydedilemedi: %1").arg(problem));
        return;
    }
    setError({});
    // Make KDE read the file again and apply it to the current power source.
    for (const char *method : {"reparseConfiguration", "refreshStatus"})
        QDBusConnection::sessionBus().asyncCall(QDBusMessage::createMethodCall(
            "org.kde.Solid.PowerManagement", "/org/kde/Solid/PowerManagement",
            "org.kde.Solid.PowerManagement", QString::fromLatin1(method)));
}

void Backend::setPowerProfile(const QString &profile)
{
    // power-profiles-daemon owns the profile, so the desktop's own menu stays in step.
    QDBusMessage call = QDBusMessage::createMethodCall("org.freedesktop.UPower.PowerProfiles",
        "/org/freedesktop/UPower/PowerProfiles", "org.freedesktop.DBus.Properties", "Set");
    call << "org.freedesktop.UPower.PowerProfiles" << "ActiveProfile"
         << QVariant::fromValue(QDBusVariant(profile == "low-power" ? QStringLiteral("power-saver") : profile));
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(call), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
        const QDBusPendingReply<> reply = *w;
        setError(reply.isError() ? tr("Mod değiştirilemedi: %1").arg(reply.error().message()) : QString());
        w->deleteLater();
        m_now["powerProfile"] = m_telemetry.powerProfile();
        Q_EMIT sampled();
    });
}
