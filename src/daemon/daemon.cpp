#include "daemon.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QJsonDocument>
#include <QJsonObject>
#include <systemd/sd-daemon.h>

namespace {
constexpr int kTickMs = 2000;
constexpr int kGpuIdlePollMs = 15000; // short enough to notice a warming GPU, long enough to let it sleep
constexpr int kMaxJson = 64 * 1024;
}

Daemon::Daemon(Options o)
    : m_options(std::move(o))
    , m_settings(loadSettings(m_options.statePath))
    , m_telemetry(m_options.root)
    , m_fans(m_options.root)
{
    m_timer.setInterval(kTickMs);
    connect(&m_timer, &QTimer::timeout, this, &Daemon::tick);
    connect(&m_smi, &QProcess::finished, this, [this](int code) {
        m_gpu = code == 0 ? parseNvidiaSmi(m_smi.readAllStandardOutput()) : GpuReading();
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
    m_fans.forget();
    m_fans.apply({});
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

void Daemon::tick()
{
    const Snapshot s = m_telemetry.read();
    if (s.gpuAsleep) {
        m_gpu = GpuReading();
        m_sinceGpuPoll.invalidate();
    } else if (m_settings.fanMode == "fixed" || m_settings.fanMode == "curve") {
        pollGpu();
    } else {
        m_gpu = GpuReading(); // the firmware watches the GPU itself in these modes
    }

    m_command = m_policy.decide(m_settings, s.cpuTemp, m_gpu.temp);
    m_error = m_fans.apply(m_command);
    if (!m_error.isEmpty())
        qWarning("fan control: %s", qPrintable(m_error));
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
    return m_error;
}

QString Daemon::Status()
{
    return QString::fromUtf8(QJsonDocument(QJsonObject{
        {"fanMode", m_settings.fanMode},
        {"applied", m_command.mode == FanCommand::Auto ? "auto" : m_command.mode == FanCommand::Max ? "max" : "manual"},
        {"rpm1", m_command.rpm1},
        {"rpm2", m_command.rpm2},
        {"reason", m_command.reason},
        {"error", m_error},
    }).toJson(QJsonDocument::Compact));
}

void Daemon::onPrepareForSleep(bool goingToSleep)
{
    if (goingToSleep) {
        stop();
    } else {
        m_fans.forget();
        start();
    }
}
