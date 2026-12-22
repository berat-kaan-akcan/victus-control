#include "profiles.h"

#include <algorithm>

Settings withProfile(Settings s, const Profile &p)
{
    if (!p.fan.isEmpty())
        s.fanMode = p.fan;
    if (p.fan == "fixed")
        s.fixedRpm1 = s.fixedRpm2 = p.fanRpm;
    if (!p.light.isEmpty())
        s.keyboardOn = p.light == "on";
    if (p.light == "on") {
        s.keyboardBrightness = p.brightness;
        s.keyboardColor = p.color;
        s.keyboardEffect = p.effect;
    }
    if (p.watts >= 0)
        s.cpuLimit = p.watts > 0;
    if (p.watts > 0) {
        s.cpuWatts = p.watts;
        s.cpuWattsBattery = std::min(s.cpuWattsBattery, p.watts); // a profile never asks more of the battery
    }
    return sanitized(s);
}

int activeProfile(const Settings &s, const QString &power)
{
    for (int i = 0; i < s.profiles.size(); ++i) {
        const Profile &p = s.profiles[i];
        const bool changesNothing = p.power.isEmpty() && p.fan.isEmpty() && p.light.isEmpty() && p.watts < 0;
        if (!changesNothing && (p.power.isEmpty() || p.power == power) && withProfile(s, p) == s)
            return i;
    }
    return -1;
}

Profile capturedProfile(const QString &name, const Settings &s, const QString &power)
{
    Profile p;
    p.name = name;
    p.power = power;
    p.fan = s.fanMode;
    p.fanRpm = s.fixedRpm1;
    p.light = s.keyboardOn ? "on" : "off";
    p.brightness = s.keyboardBrightness;
    p.color = s.keyboardColor;
    p.effect = s.keyboardEffect;
    p.watts = s.cpuLimit ? s.cpuWatts : 0;
    return p;
}
