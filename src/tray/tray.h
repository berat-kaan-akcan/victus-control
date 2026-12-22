#pragma once
#include "battery.h"
#include "settings.h"
#include "telemetry.h"

#include <QElapsedTimer>
#include <QFileSystemWatcher>
#include <QDBusMessage>
#include <QMenu>
#include <QSystemTrayIcon>
#include <QTimer>

// The icon beside the clock: shows the temperature, switches the power and fan mode, opens the app.
class Tray : public QObject {
    Q_OBJECT
public:
    explicit Tray(const QString &root = QStringLiteral("/"));
    QMenu &menu() { return m_menu; }
    QString toolTip() const { return m_icon.toolTip(); }

public Q_SLOTS:
    void refresh();

private:
    void addChoices(const QString &title, const QString &kind, const QList<std::pair<QString, QString>> &choices);
    void choose(const QString &kind, const QString &value);
    void check(const QString &kind, const QString &value, bool enabled = true);
    void readSettings();
    void readFanMode();
    void draw();
    void openApp();
    void listProfiles();
    void applyProfile(int index);
    void send(const QDBusMessage &call);
    void checkProfile();

    Telemetry m_telemetry;
    QMenu m_menu;
    QSystemTrayIcon m_icon;
    QTimer m_timer;
    QFileSystemWatcher m_files;
    Snapshot m_now;
    BatteryClock m_battery;
    QElapsedTimer m_sinceRead;
    Settings m_settings; // as the app stored them, with the fan mode the service really has
    QString m_fanMode, m_drawn;
    QList<QAction *> m_profiles;
};
