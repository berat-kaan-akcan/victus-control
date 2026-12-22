#include "lighteffect.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kCoolest = 45, kHottest = 90; // °C, blue and red
constexpr double kBlue = 220;                  // hue in degrees
constexpr double kFollowSeconds = 2.5;
constexpr double kDimmest = 0.05; // never quite dark, so it does not look switched off

int fromHue(double degrees)
{
    const auto channel = [degrees](double offset) {
        const double k = std::fmod(offset + degrees / 60, 6);
        return int(std::lround(255 * (1 - std::clamp(std::min(k, 4 - k), 0.0, 1.0))));
    };
    return channel(5) << 16 | channel(3) << 8 | channel(1);
}

int scaled(int rgb, double level)
{
    int out = 0;
    for (int shift : {16, 8, 0})
        out |= int(std::lround((rgb >> shift & 255) * level)) << shift;
    return out;
}

double bySpeed(const Settings &s, const std::array<double, 3> &slowNormalFast)
{
    return slowNormalFast[s.keyboardSpeed == "slow" ? 0 : s.keyboardSpeed == "fast" ? 2 : 1];
}
}

QString LightEffect::active(const Settings &s, bool plugged)
{
    return s.keyboardOn && (plugged || s.keyboardEffectOnBattery) ? s.keyboardEffect : QStringLiteral("none");
}

int LightEffect::frameMs(const QString &effect)
{
    return effect == "breathe" ? 50 : effect == "cycle" ? 100 : effect == "temperature" ? 200 : 0;
}

int LightEffect::color(const Settings &s, const QString &effect, double seconds, std::optional<double> temp)
{
    const int chosen = s.keyboardColor.mid(1).toInt(nullptr, 16);
    if (effect != "temperature" || !temp)
        m_temp.reset();
    if (effect == "breathe") {
        const double wave = (1 + std::cos(2 * kPi * seconds / bySpeed(s, {8, 5, 3}))) / 2;
        return scaled(chosen, kDimmest + (1 - kDimmest) * wave * wave); // squared: the eye sees dim light as brighter
    }
    if (effect == "cycle")
        return fromHue(std::fmod(360 * seconds / bySpeed(s, {60, 30, 12}), 360));
    if (effect == "temperature" && temp) {
        m_temp = m_temp ? *m_temp + (*temp - *m_temp) * (1 - std::exp((m_at - seconds) / kFollowSeconds)) : *temp;
        m_at = seconds;
        return fromHue(kBlue * (1 - std::clamp((*m_temp - kCoolest) / (kHottest - kCoolest), 0.0, 1.0)));
    }
    return chosen;
}
