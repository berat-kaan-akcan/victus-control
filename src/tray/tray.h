#pragma once
#include "telemetry.h"

#include <QFileSystemWatcher>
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

    Telemetry m_telemetry;
    QMenu m_menu;
    QSystemTrayIcon m_icon;
    QTimer m_timer;
    QFileSystemWatcher m_files;
    Snapshot m_now;
    QString m_fanMode, m_drawn;
    bool m_showTemp = true;
};
