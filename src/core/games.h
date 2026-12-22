#pragma once
#include "settings.h"

#include <QString>
#include <QStringList>

// Names of the games one user is running, most certain first. Knows Steam, Lutris, Heroic, Prism Launcher,
// Wine, CachyOS' game-performance, applications in the Game category and the ones the settings name.
QStringList runningGames(const QString &root, uint uid, const Settings &s);

// Turns single readings into "a game is running", without a gap while a launcher hands over to the game.
class GameWatch {
public:
    // `final` skips the waiting, for a change the user just made.
    QString update(const QStringList &games, bool final = false);

private:
    QString m_current;
    int m_misses = 0;
};
