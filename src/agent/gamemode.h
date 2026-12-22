#pragma once
#include "games.h"
#include "telemetry.h"

#include <QDBusServiceWatcher>
#include <QObject>

// Holds the performance profile and a fan mode while a game runs. Both services take them back by themselves
// when this process ends, and neither overwrites what the user has chosen.
class GameMode : public QObject {
    Q_OBJECT
public:
    explicit GameMode(QString root);
    // `now` ends a game without waiting for a second look.
    void check(const Settings &s, bool now);
    QString status() const;

Q_SIGNALS:
    void started(const QString &text);

private Q_SLOTS:
    void onProfileReleased(uint cookie);

private:
    void holdPerformance(bool on);
    void setFans(const QString &mode);

    QString m_root, m_game;
    Telemetry m_telemetry;
    GameWatch m_watch;
    QDBusServiceWatcher m_services;
    std::optional<bool> m_plugged;
    bool m_performanceAsked = false, m_announced = false;
    std::optional<uint> m_hold;
    QString m_fansAsked, m_fans;
};
