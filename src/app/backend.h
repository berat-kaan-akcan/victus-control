#pragma once
#include "battery.h"
#include "intelapps.h"
#include "lighteffect.h"
#include "memory.h"
#include "settings.h"
#include "ssd.h"
#include "telemetry.h"

#include <QColor>
#include <QElapsedTimer>
#include <QFileSystemWatcher>
#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QVariantMap>
#include <functional>
#include <qqmlintegration.h>

// Bridges the core library, the fan service and the system power profile to QML.
class Backend : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // A missing reading is absent from the map, so QML sees `undefined` and shows a dash.
    Q_PROPERTY(QVariantMap now READ now NOTIFY sampled)
    Q_PROPERTY(QVariantList cpuTempHistory READ cpuTempHistory NOTIFY sampled)
    Q_PROPERTY(QVariantList gpuTempHistory READ gpuTempHistory NOTIFY sampled)
    // { now, day, week, health }: seconds, and lists of { t, v } with percentages. Empty lists when nothing is known.
    Q_PROPERTY(QVariantMap batteryHistory READ batteryHistory NOTIFY batteryHistoryChanged)
    // Who wakes the graphics card, as the service saw it. Only read when somebody asks for it.
    Q_PROPERTY(QVariantMap gpuUse READ gpuUse NOTIFY gpuUseChanged)
    // [{ id, name, restart }]: start with the Intel card only. restart: runs now, but was started before that.
    Q_PROPERTY(QVariantList intelApps READ intelApps NOTIFY gpuUseChanged)
    // NVMe disks: [{ model, size, firmware, health, used, problem, ... }]. disksRead: the system has answered.
    Q_PROPERTY(QVariantList disks READ disks NOTIFY disksChanged)
    Q_PROPERTY(bool disksRead READ disksRead NOTIFY disksChanged)
    Q_PROPERTY(QVariantList apps READ apps NOTIFY sampled)
    Q_PROPERTY(QVariantMap settings READ settings NOTIFY settingsChanged)
    // Index of the profile that matches everything right now, or -1.
    Q_PROPERTY(int activeProfile READ activeProfile NOTIFY activeProfileChanged)
    Q_PROPERTY(QVariantMap versions READ versions NOTIFY versionsChanged)
    // Is the fan service running, and what is it doing right now?
    Q_PROPERTY(bool serviceRunning READ serviceRunning NOTIFY serviceChanged)
    Q_PROPERTY(QVariantMap service READ service NOTIFY serviceChanged)
    // { game, performance, fans } from the watcher; empty while it is not running
    Q_PROPERTY(QVariantMap game READ game NOTIFY gameChanged)
    // low-power | balanced | performance, as the system reports it
    Q_PROPERTY(QString powerProfile READ powerProfile NOTIFY sampled)
    // { plugged, battery }: what KDE switches to when the charger comes and goes. Empty without KDE.
    Q_PROPERTY(QVariantMap sourceModes READ sourceModes NOTIFY sourceModesChanged)
    // { busy, before, after } in MB of free RAM; empty until the disk cache was emptied once
    // What the OMEN key does: { action, other }. Empty without KDE's shortcut service.
    Q_PROPERTY(QVariantMap hotkey READ hotkey NOTIFY hotkeyChanged)
    Q_PROPERTY(QVariantMap cleaning READ cleaning NOTIFY cleaningChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(int refreshRate READ refreshRate NOTIFY sampled)
    Q_PROPERTY(QString saveError READ saveError NOTIFY settingsChanged)
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)

public:
    explicit Backend(QObject *parent = nullptr);

    QVariantMap now() const { return m_now; }
    QVariantList cpuTempHistory() const { return m_cpuHistory; }
    QVariantList gpuTempHistory() const { return m_gpuHistory; }
    QVariantMap gpuUse() const { return m_gpuUse; }
    Q_INVOKABLE void refreshGpuUse();
    QVariantList intelApps() const { return m_intelList; }
    Q_INVOKABLE void useIntel(const QString &id, bool on);
    void readGpuUse(const QByteArray &json); // what the service answered
    QVariantMap batteryHistory() const { return m_batteryHistory; }
    QVariantList disks() const { return m_disks; }
    bool disksRead() const { return m_disksRead; }
    QVariantList apps() const { return m_apps; }
    void setRoot(const QString &root); // for tests: read the sensors of a pretend computer
    QVariantMap settings() const;
    QVariantMap versions() const { return m_versions; }
    QString saveError() const { return m_saveError; }
    bool active() const { return m_timer.isActive(); }
    void setActive(bool on);

    Q_INVOKABLE void set(const QString &key, const QVariant &value);
    bool serviceRunning() const { return m_serviceRunning; }
    QVariantMap service() const { return m_service; }
    QString powerProfile() const { return m_now["powerProfile"].toString(); }
    int refreshRate() const;
    QString error() const { return m_error; }

    QVariantMap sourceModes() const { return m_sourceModes; }
    QVariantMap hotkey() const { return m_hotkey; }

    QVariantMap game() const { return m_game; }
    // yes | no | auto: does this application count as a game?
    Q_INVOKABLE void countAsGame(const QString &app, const QString &answer);

    // The light as the service would show it, for the drawing of the keyboard.
    Q_INVOKABLE QColor keyboardColorAt(double seconds);

    int activeProfile() const;
    Q_INVOKABLE void applyProfile(int index);
    // Changing the active profile applies the change, too.
    Q_INVOKABLE void setProfile(int index, const QString &key, const QVariant &value);
    Q_INVOKABLE int addProfile(); // of what is set right now
    Q_INVOKABLE void removeProfile(int index);

    QVariantMap cleaning() const { return m_cleaning; }
    Q_INVOKABLE void dropCaches();

    // 0 removes the limit.
    Q_INVOKABLE void setMemoryLimit(const QString &app, int mb);
    Q_INVOKABLE void setSourceMode(const QString &source, const QString &mode);
    Q_INVOKABLE void setSlowScreenOnBattery(bool on);
    Q_INVOKABLE void setHotkey(const QString &action); // _launch | power | fans, or empty
    Q_INVOKABLE void setPowerProfile(const QString &profile);
    Q_INVOKABLE void setFixedRpm(int fan, int rpm);
    Q_INVOKABLE void setCurvePoint(int fan, int index, int percent);

Q_SIGNALS:
    void sampled();
    void settingsChanged();
    void versionsChanged();
    void activeChanged();
    void serviceChanged();
    void errorChanged();
    void sourceModesChanged();
    void hotkeyChanged();
    void gameChanged();
    void cleaningChanged();
    void activeProfileChanged();
    void batteryHistoryChanged();
    void gpuUseChanged();
    void disksChanged();

private Q_SLOTS:
    void readPowerProfile();

private:
    void describeBattery();
    void readIntelApps(const QVariantList &holders);
    void readBatteryHistory();
    void readBatteryHealth();
    void readDisks();
    void askUPower(const QString &kind, std::function<void(const QList<HistoryPoint> &)> then);
    void sample();
    void pollGpu();
    void readVersions();
    void store(const Settings &s);
    void sendSettings();
    void refreshService();
    void refreshGame();
    void readModes();
    void readHotkey();
    void readMemory();
    void applyMemoryLimits();
    void switchWatcher();
    void finishModeChange(const QString &problem);
    void setError(const QString &e);
    void endGameFans();
    void followFile();

    Telemetry m_telemetry;
    Settings m_settings;
    LightEffect m_effect;
    QString m_settingsPath, m_saveError;
    QFileSystemWatcher m_files;
    QTimer m_timer, m_sendTimer, m_limitTimer;
    bool m_serviceRunning = false;
    QVariantMap m_service, m_game, m_cleaning;
    QString m_error, m_powerdevilrc, m_unitDir;
    QHash<QString, QStringList> m_units; // of the running applications
    QVariantMap m_sourceModes, m_hotkey;
    QProcess m_smi;
    QElapsedTimer m_sinceGpuPoll;
    GpuReading m_gpu;
    QVariantMap m_now, m_versions;
    Snapshot m_last;
    BatteryClock m_battery;
    std::optional<double> m_typicalWatts; // on battery, over the last week
    QVariantMap m_batteryHistory, m_gpuUse;
    IntelApps m_intel;
    QVariantList m_intelList;
    QByteArray m_gpuJson;
    QElapsedTimer m_sinceSample, m_sinceBatteryHistory, m_sinceDisks;
    QVariantList m_disks;
    bool m_disksRead = false;
    QVariantList m_cpuHistory, m_gpuHistory, m_apps;
};
