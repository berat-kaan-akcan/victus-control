#include "keyboard.h"
#include "sysfs.h"

#include <QDir>

KeyboardLight::KeyboardLight(const QString &root)
    : m_leds(root + "/sys/class/leds")
{
}

bool KeyboardLight::writeColor(const QString &zone, int rgb) const
{
    return spit(m_leds + '/' + zone + "/multi_intensity",
                QByteArray::number(rgb >> 16) + ' ' + QByteArray::number(rgb >> 8 & 255) + ' ' + QByteArray::number(rgb & 255));
}

void KeyboardLight::paint(int rgb)
{
    if (!m_last || m_last->rgb == rgb)
        return;
    m_last->rgb = rgb;
    for (const QString &zone : std::as_const(m_zones)) {
        if (!writeColor(zone, rgb)) {
            m_last.reset(); // the next apply() tries again and reports it
            return;
        }
    }
}

QString KeyboardLight::apply(const Settings &s, std::optional<int> rgb)
{
    const QStringList zones = QDir(m_leds).entryList({"hp::kbd_backlight", "hp::kbd_zoned_backlight-*"},
                                                     QDir::Dirs | QDir::NoDotAndDotDot);
    if (zones != m_zones) {
        m_zones = zones;
        m_last.reset();
    }
    const Light light{s.keyboardOn, s.keyboardBrightness, s.keyboardColor,
                      rgb.value_or(s.keyboardColor.mid(1).toInt(nullptr, 16))};
    if (m_zones.isEmpty() || m_last == light)
        return {};

    // Only an effect moved on: leave a brightness that was changed elsewhere alone.
    if (m_last && *m_last == Light{light.on, light.brightness, light.chosen, m_last->rgb}) {
        paint(light.rgb);
        return m_last ? QString() : QStringLiteral("could not set the keyboard light");
    }

    const int level = light.on ? qRound(light.brightness * 2.55) : 0;
    for (const QString &zone : std::as_const(m_zones)) {
        // Brightness first: writing the colour makes the kernel set the current brightness again
        // from a worker, which could otherwise overwrite the new one.
        if (!spit(m_leds + '/' + zone + "/brightness", level) || !writeColor(zone, light.rgb)) {
            m_last.reset();
            return QStringLiteral("could not set the keyboard light");
        }
    }
    m_last = light;
    return {};
}
