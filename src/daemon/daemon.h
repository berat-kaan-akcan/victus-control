#pragma once
#include "fancontrol.h"
#include "telemetry.h"

#include <QDBusContext>
#include <QElapsedTimer>
#include <QObject>
#include <QProcess>
#include <QTimer>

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
    void onPrepareForSleep(bool goingToSleep);

private:
    void tick();
    void pollGpu();
    bool callerMayChange();

    Options m_options;
    Settings m_settings;
    Telemetry m_telemetry;
    FanDevice m_fans;
    FanPolicy m_policy;
    FanCommand m_command;
    QString m_error;
    GpuReading m_gpu;
    QProcess m_smi;
    QElapsedTimer m_sinceGpuPoll;
    QTimer m_timer;
};
