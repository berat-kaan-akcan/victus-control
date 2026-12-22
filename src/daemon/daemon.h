#pragma once
#include "charge.h"
#include "fancontrol.h"
#include "keyboard.h"
#include "telemetry.h"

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
    };
    explicit Daemon(Options o);
    void start();
    void stop(); // hands the fans back to the firmware

public Q_SLOTS:
    // JSON settings; returns an empty string or what went wrong.
    Q_SCRIPTABLE QString ApplySettings(const QString &json);
    Q_SCRIPTABLE QString Status();
    // fixed | curve | max for as long as the caller stays on the bus, empty to end it. Never stored.
    Q_SCRIPTABLE QString SetGameFans(const QString &mode);
    void onPrepareForSleep(bool goingToSleep);

private:
    void tick();
    void endGameFans();
    void pollGpu();
    void applyCharge(const Snapshot &s);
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
    KeyboardLight m_keyboard;
    QString m_chargeError, m_keyboardError;
    GpuReading m_gpu;
    QProcess m_smi;
    QElapsedTimer m_sinceGpuPoll;
    QTimer m_timer;
};
