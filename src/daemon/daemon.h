#pragma once
#include "charge.h"
#include "fancontrol.h"
#include "gpuwatch.h"
#include "keyboard.h"
#include "lighteffect.h"
#include "powerlimit.h"
#include "telemetry.h"

#include <QDate>
#include <QDBusContext>
#include <QDBusServiceWatcher>
#include <QElapsedTimer>
#include <QObject>
#include <QProcess>
#include <QTimer>
#include <memory>

// The only part that writes to the hardware. Runs as root, accepts settings over D-Bus.
class Daemon : public QObject, protected QDBusContext {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.victuskontrol.Daemon1")

public:
    struct Options {
        QString root = QStringLiteral("/");
        QString statePath;
        bool authorize = true;
        QString nvidiaSmi; // empty: leave the graphics card alone
        QString powerSavePath() const;
        QString healthPath() const;
    };
    explicit Daemon(Options o);
    void start();
    void stop(); // hands the fans back to the firmware

public Q_SLOTS:
    // JSON settings; returns an empty string or what went wrong.
    Q_SCRIPTABLE QString ApplySettings(const QString &json);
    Q_SCRIPTABLE QString Status();
    // Changes only the fan mode, for callers that do not know the other settings. Ends a game's own mode.
    Q_SCRIPTABLE QString SetFanMode(const QString &mode);
    // fixed | curve | max for as long as the caller stays on the bus, empty to end it. Never stored.
    Q_SCRIPTABLE QString SetGameFans(const QString &mode);
    // Empties the disk cache. Loses nothing: unwritten data stays.
    Q_SCRIPTABLE QString DropCaches();
    // [{ day, percent }], one entry for each day the computer was on.
    Q_SCRIPTABLE QString BatteryHealth();
    // Who woke the graphics card and who has it open. Asking does not wake it.
    Q_SCRIPTABLE QString GraphicsUse();
    void onPrepareForSleep(bool goingToSleep);

private:
    void tick();
    void endGameFans();
    void pollGpu();
    void limitGpu(bool asleep);
    void applyCharge(const Snapshot &s);
    void lightKeyboard(const Snapshot &s);
    void noteHealth(const Snapshot &s);
    void watchGpu();
    int effectColor();
    QString problem() const;
    bool callerMayChange();

    Options m_options;
    Settings m_settings;
    Telemetry m_telemetry;
    FanDevice m_fans;
    FanPolicy m_policy;
    QString m_gameFans;
    std::unique_ptr<QDBusServiceWatcher> m_gameCaller;
    FanCommand m_command;
    QString m_error;
    ChargeDevice m_charge;
    ChargePolicy m_chargePolicy;
    bool m_chargePaused = false;
    std::optional<bool> m_plugged;
    int m_sinceChargeCheck = 0;
    QDate m_healthDay;
    GpuWatch m_gpuWatch;
    OpenWatcher m_opens;
    QElapsedTimer m_sinceWatchTry;
    KeyboardLight m_keyboard;
    LightEffect m_effect;
    QString m_effectName = QStringLiteral("none");
    std::optional<double> m_cpuTemp;
    QElapsedTimer m_sinceEffect;
    QTimer m_effectTimer;
    QString m_chargeError, m_keyboardError;
    PowerLimit m_power;
    QString m_powerError, m_gpuLimitError;
    int m_gpuLimit = 0; // MHz last asked for, 0 is none
    QProcess m_limitSmi;
    QElapsedTimer m_sinceGpuLimit;
    GpuReading m_gpu;
    QProcess m_smi;
    QElapsedTimer m_sinceGpuPoll;
    QTimer m_timer;
};
