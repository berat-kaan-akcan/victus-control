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
    // `rgb` replaces the chosen colour while an effect runs.
    QString apply(const Settings &s, std::optional<int> rgb = {});
    // One frame of an effect: only the colour, only when it changed, and only after apply() worked.
    void paint(int rgb);

private:
    struct Light {
        bool on;
        int brightness;
        QString chosen;
        int rgb; // shown right now
        bool operator==(const Light &) const = default;
    };
    bool writeColor(const QString &zone, int rgb) const;
    QString m_leds;
    QStringList m_zones;
    std::optional<Light> m_last;
};
