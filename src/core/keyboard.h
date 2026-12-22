#pragma once
#include "settings.h"

#include <QString>
#include <QStringList>
#include <optional>

// The keyboard backlight LEDs of the hp-omen-extra driver below `root`. All zones share one colour.
class KeyboardLight {
public:
    explicit KeyboardLight(const QString &root = QStringLiteral("/"));
    bool present() const { return !m_zones.isEmpty(); }
    // Writes only on a change, or when the driver has just appeared.
    // Empty on success or without the driver, otherwise what went wrong.
    QString apply(const Settings &s);

private:
    struct Light {
        bool on;
        int brightness;
        QString color;
        bool operator==(const Light &) const = default;
    };
    QString m_leds;
    QStringList m_zones;
    std::optional<Light> m_last;
};
