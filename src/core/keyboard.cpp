#include "keyboard.h"
#include "sysfs.h"

#include <QDir>

KeyboardLight::KeyboardLight(const QString &root)
    : m_leds(root + "/sys/class/leds")
{
}

QString KeyboardLight::apply(const Settings &s)
{
    const QStringList zones = QDir(m_leds).entryList({"hp::kbd_backlight", "hp::kbd_zoned_backlight-*"},
                                                     QDir::Dirs | QDir::NoDotAndDotDot);
    if (zones != m_zones) {
        m_zones = zones;
        m_last.reset();
    }
    const Light light{s.keyboardOn, s.keyboardBrightness, s.keyboardColor};
    if (m_zones.isEmpty() || m_last == light)
        return {};

    const int rgb = light.color.mid(1).toInt(nullptr, 16);
    const QByteArray color = QByteArray::number(rgb >> 16) + ' ' + QByteArray::number(rgb >> 8 & 255) + ' '
        + QByteArray::number(rgb & 255);
    const int level = light.on ? qRound(light.brightness * 2.55) : 0;
    for (const QString &zone : std::as_const(m_zones)) {
        const QString dir = m_leds + '/' + zone;
        // Brightness first: writing the colour makes the kernel set the current brightness again
        // from a worker, which could otherwise overwrite the new one.
        if (!spit(dir + "/brightness", level) || !spit(dir + "/multi_intensity", color)) {
            m_last.reset();
            return QStringLiteral("could not set the keyboard light");
        }
    }
    m_last = light;
    return {};
}
