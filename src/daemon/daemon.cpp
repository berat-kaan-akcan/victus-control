#include "daemon.h"
#include "battery.h"
#include "sysfs.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDateTime>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <cerrno>
#include <cstring>
#include <systemd/sd-daemon.h>

namespace {
constexpr int kTickMs = 2000;
constexpr int kGpuIdlePollMs = 15000; // short enough to notice a warming GPU, long enough to let it sleep
constexpr int kGpuLimitMs = 60000; // the driver may forget the limit; long enough for the GPU to fall asleep between
constexpr int kChargeCheckTicks = 15; // ask the firmware twice a minute whether it still agrees
constexpr int kWatchTryMs = 60000;
constexpr int kMaxJson = 64 * 1024;
}

QString Daemon::Options::powerSavePath() const
{
    return QFileInfo(statePath).path() + "/cpu-power-before";
}

QString Daemon::Options::healthPath() const
{
    return QFileInfo(statePath).path() + "/battery-health";
}

Daemon::Daemon(Options o)
    : m_options(std::move(o))
    , m_settings(loadSettings(m_options.statePath))
    , m_telemetry(m_options.root)
    , m_fans(m_options.root)
    , m_charge(m_options.root)
    , m_gpuWatch(m_options.root)
    , m_keyboard(m_options.root)
    , m_power(m_options.root, m_options.powerSavePath())
{
    m_timer.setInterval(kTickMs);
    connect(&m_timer, &QTimer::timeout, this, &Daemon::tick);
    connect(&m_effectTimer, &QTimer::timeout, this, [this] { m_keyboard.paint(effectColor()); });
    connect(&m_opens, &OpenWatcher::opened, this, [this](qint64 pid) { m_gpuWatch.opened(pid, QDateTime::currentSecsSinceEpoch()); });
    connect(&m_smi, &QProcess::finished, this, [this](int code) {
        m_gpu = code == 0 ? parseNvidiaSmi(m_smi.readAllStandardOutput()) : GpuReading();
    });
    connect(&m_limitSmi, &QProcess::finished, this, [this](int code) {
        m_gpuLimitError = code == 0 ? QString() : QStringLiteral("the graphics card did not accept the speed limit");
        if (code != 0)
            qWarning("nvidia-smi: %s", m_limitSmi.readAllStandardOutput().trimmed().constData());
    });
}

void Daemon::start()
{
    tick();
    m_timer.start();
}

void Daemon::stop()
{
    m_timer.stop();
    m_effectTimer.stop();
    if (std::exchange(m_effectName, QStringLiteral("none")) != "none")
        m_keyboard.apply(m_settings); // not frozen in the middle of a dim moment
    m_fans.forget();
    m_fans.apply({});
}

void Daemon::applyCharge(const Snapshot &s)
{
    // Plugging in can reset the firmware, so check right away then.
    const bool verify = s.plugged != m_plugged || ++m_sinceChargeCheck >= kChargeCheckTicks;
    if (verify)
        m_sinceChargeCheck = 0;
    m_plugged = s.plugged;
    m_chargePaused = m_chargePolicy.pause(m_settings, s.batteryPercent);
    m_chargeError = m_charge.apply(m_chargePaused, verify);
}

void Daemon::noteHealth(const Snapshot &s)
{
    const QDate today = QDate::currentDate();
    if (m_healthDay == today || !s.batteryFullWh || !s.batteryDesignWh)
        return;
    m_healthDay = today; // also when it fails: once a day is enough to complain
    if (!recordHealth(m_options.healthPath(), {today, *s.batteryFullWh, *s.batteryDesignWh}))
        qWarning("could not write %s", qPrintable(m_options.healthPath()));
}

void Daemon::watchGpu()
{
    m_gpuWatch.tick(QDateTime::currentSecsSinceEpoch());
    // Early after a start the driver may not have made its device files yet.
    if (!m_gpuWatch.present() || m_opens.active()
        || (m_sinceWatchTry.isValid() && m_sinceWatchTry.elapsed() < kWatchTryMs))
        return;
    m_sinceWatchTry.start();
    QStringList files = m_gpuWatch.nodes();
    if (m_options.root != "/")
        for (QString &f : files)
            f.prepend(m_options.root);
    if (!m_opens.watch(files))
        qWarning("cannot see who opens the graphics card: %s", strerror(errno));
}

int Daemon::effectColor()
{
    return m_effect.color(m_settings, m_effectName, m_sinceEffect.elapsed() / 1000.0, m_cpuTemp);
}

void Daemon::lightKeyboard(const Snapshot &s)
{
    m_cpuTemp = s.cpuTemp;
    const QString effect = LightEffect::active(m_settings, s.plugged.value_or(true));
    if (effect != m_effectName || !m_sinceEffect.isValid()) {
        m_effectName = effect;
        m_effect = {};
        m_sinceEffect.start();
    }
    m_keyboardError = m_keyboard.apply(m_settings, effectColor());
    const int frame = m_keyboard.present() ? LightEffect::frameMs(effect) : 0;
    if (!frame)
        m_effectTimer.stop();
    else if (!m_effectTimer.isActive() || m_effectTimer.interval() != frame)
        m_effectTimer.start(frame);
}

QString Daemon::problem() const
{
    return !m_error.isEmpty() ? m_error : !m_chargeError.isEmpty() ? m_chargeError
        : !m_powerError.isEmpty() ? m_powerError : m_keyboardError;
}

void Daemon::pollGpu()
{
    if (m_options.root != "/" || m_smi.state() != QProcess::NotRunning)
        return;
    if (m_sinceGpuPoll.isValid() && m_sinceGpuPoll.elapsed() < gpuPollIntervalMs(m_gpu, kGpuIdlePollMs))
        return;
    m_sinceGpuPoll.start();
    m_smi.start("/usr/bin/nvidia-smi", {"--query-gpu=temperature.gpu,power.draw,utilization.gpu,clocks.gr,"
                                        "memory.used,memory.total",
                                        "--format=csv,noheader,nounits"});
}

void Daemon::limitGpu(bool asleep)
{
    if (m_options.nvidiaSmi.isEmpty() || m_limitSmi.state() != QProcess::NotRunning)
        return;
    if (asleep) {
        m_sinceGpuLimit.invalidate(); // set it again as soon as something wakes the card
        return;
    }
    const int wanted = m_settings.gpuLimit ? m_settings.gpuMaxMhz : 0;
    if (wanted == m_gpuLimit && (!wanted || (m_sinceGpuLimit.isValid() && m_sinceGpuLimit.elapsed() < kGpuLimitMs)))
        return;
    m_gpuLimit = wanted;
    m_sinceGpuLimit.start();
    m_limitSmi.start(m_options.nvidiaSmi, wanted ? QStringList{"-lgc", QString("210,%1").arg(wanted)} : QStringList{"-rgc"});
}

void Daemon::tick()
{
    Settings fans = m_settings;
    if (!m_gameFans.isEmpty())
        fans.fanMode = m_gameFans;
    const Snapshot s = m_telemetry.read();
    if (s.gpuAsleep) {
        m_gpu = GpuReading();
        m_sinceGpuPoll.invalidate();
    } else if (fans.fanMode == "fixed" || fans.fanMode == "curve" || m_command.mode == FanCommand::Manual) {
        pollGpu();
    } else {
        m_gpu = GpuReading(); // the firmware watches the GPU itself in these modes
    }

    m_command = m_policy.decide(fans, s.cpuTemp, m_gpu.temp, s.fan1Rpm);
    m_error = m_fans.apply(m_command);
    if (!m_error.isEmpty())
        qWarning("fan control: %s", qPrintable(m_error));
    applyCharge(s);
    noteHealth(s);
    watchGpu();
    lightKeyboard(s);
    m_powerError = m_power.apply(!m_settings.cpuLimit ? std::nullopt
        : std::optional(s.plugged.value_or(true) ? m_settings.cpuWatts : m_settings.cpuWattsBattery));
    limitGpu(s.gpuAsleep);
    for (const QString &e : {m_chargeError, m_keyboardError, m_powerError})
        if (!e.isEmpty())
            qWarning("%s", qPrintable(e));
    // Only a completed round counts as alive; a hang lets systemd restart us.
    sd_notify(0, "WATCHDOG=1");
}

bool Daemon::callerMayChange()
{
    if (!m_options.authorize || !calledFromDBus())
        return true;
    QProcess check;
    check.start("/usr/bin/pkcheck", {"--action-id", "org.victuskontrol.set-fans",
                                     "--system-bus-name", message().service()});
    return check.waitForFinished(3000) && check.exitStatus() == QProcess::NormalExit && check.exitCode() == 0;
}

QString Daemon::ApplySettings(const QString &json)
{
    if (json.size() > kMaxJson)
        return QStringLiteral("settings too large");
    if (!QJsonDocument::fromJson(json.toUtf8()).isObject())
        return QStringLiteral("settings are not valid JSON");
    if (!callerMayChange())
        return QStringLiteral("not authorized");
    m_settings = settingsFromJson(json.toUtf8());
    if (!saveSettings(m_options.statePath, m_settings))
        qWarning("could not save %s", qPrintable(m_options.statePath));
    tick();
    return problem();
}

void Daemon::endGameFans()
{
    m_gameCaller.reset();
    m_gameFans.clear();
}

QString Daemon::SetFanMode(const QString &mode)
{
    if (!QStringList{"auto", "fixed", "curve", "max"}.contains(mode))
        return QStringLiteral("unknown fan mode");
    if (!callerMayChange())
        return QStringLiteral("not authorized");
    endGameFans();
    m_settings.fanMode = mode;
    if (!saveSettings(m_options.statePath, m_settings))
        qWarning("could not save %s", qPrintable(m_options.statePath));
    tick();
    return m_error;
}

QString Daemon::SetGameFans(const QString &mode)
{
    if (!QStringList{"", "fixed", "curve", "max"}.contains(mode))
        return QStringLiteral("unknown fan mode");
    if (!callerMayChange())
        return QStringLiteral("not authorized");
    endGameFans();
    if (!mode.isEmpty() && calledFromDBus()) {
        m_gameFans = mode;
        // If the caller crashes, the user's own mode has to come back.
        m_gameCaller = std::make_unique<QDBusServiceWatcher>(message().service(), connection(),
                                                             QDBusServiceWatcher::WatchForUnregistration);
        connect(m_gameCaller.get(), &QDBusServiceWatcher::serviceUnregistered, this, [this] {
            m_gameCaller.release()->deleteLater(); // it is the sender
            endGameFans();
            tick();
        });
    }
    tick();
    return m_error;
}

QString Daemon::DropCaches()
{
    if (!callerMayChange())
        return QStringLiteral("not authorized");
    return spit(m_options.root + "/proc/sys/vm/drop_caches", "3") ? QString()
                                                                 : QStringLiteral("could not empty the disk cache");
}

QString Daemon::BatteryHealth()
{
    QJsonArray out;
    for (const HealthEntry &e : readHealth(m_options.healthPath()))
        out.append(QJsonObject{{"day", e.day.toString(Qt::ISODate)}, {"percent", e.percent()}});
    return QString::fromUtf8(QJsonDocument(out).toJson(QJsonDocument::Compact));
}

QString Daemon::GraphicsUse()
{
    uint viewer = 0;
    if (calledFromDBus()) {
        const QDBusReply<uint> uid = connection().interface()->serviceUid(message().service());
        viewer = uid.isValid() ? uid.value() : uint(-1);
    }
    QJsonObject o = m_gpuWatch.report(QDateTime::currentSecsSinceEpoch(), viewer);
    o["watching"] = m_opens.active();
    return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
}

QString Daemon::Status()
{
    return QString::fromUtf8(QJsonDocument(QJsonObject{
        {"fanMode", m_settings.fanMode},
        {"gameFans", m_gameFans},
        {"applied", m_command.mode == FanCommand::Auto ? "auto" : m_command.mode == FanCommand::Max ? "max" : "manual"},
        {"rpm1", m_command.rpm1},
        {"rpm2", m_command.rpm2},
        {"reason", m_command.reason},
        {"error", problem()},
        {"charge", !m_charge.present() ? "missing" : m_chargePaused ? "paused" : "auto"},
        {"keyboard", m_keyboard.present()},
        {"keyboardEffect", m_effectName},
        {"cpuLimit", !m_power.present() ? "missing" : m_settings.cpuLimit ? "on" : "off"},
        {"gpuLimit", m_gpuLimit},
        {"powerError", !m_powerError.isEmpty() ? m_powerError : m_gpuLimitError},
    }).toJson(QJsonDocument::Compact));
}

void Daemon::onPrepareForSleep(bool goingToSleep)
{
    if (goingToSleep) {
        stop();
    } else {
        m_fans.forget();
        m_charge.forget();
        m_gpuWatch.computerWoke();
        m_sinceGpuLimit.invalidate();
        start();
    }
}
