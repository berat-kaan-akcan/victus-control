#pragma once
#include "settings.h"

#include <QString>
#include <optional>

// What colour the keyboard has at a given moment. Only computes, never writes.
class LightEffect {
public:
    // none | breathe | cycle | temperature: the effect to show right now.
    static QString active(const Settings &s, bool plugged);
    // How often the colour has to be worked out again, 0 for a steady light.
    static int frameMs(const QString &effect);
    // 0xRRGGBB. `seconds` counts from the start of the effect and must not go backwards.
    int color(const Settings &s, const QString &effect, double seconds, std::optional<double> temp);

private:
    std::optional<double> m_temp; // follows the sensor slowly, so the colour never jumps
    double m_at = 0;
};
