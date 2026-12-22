#pragma once
#include "settings.h"

// What the settings become when the profile is switched on. The power mode is not part of them.
Settings withProfile(Settings s, const Profile &p);
// The first profile everything matches right now, or -1.
int activeProfile(const Settings &s, const QString &power);
// A profile of what is set right now.
Profile capturedProfile(const QString &name, const Settings &s, const QString &power);
