#pragma once
#include <QByteArray>
#include <QList>
#include <QString>

struct CurvePoint {
    int temp = 0, percent = 0;
    bool operator==(const CurvePoint &) const = default;
};

struct Settings {
    bool chargeLimitEnabled = true;
    int chargeStop = 80;
    int chargeStart = 75;
    bool keyboardOn = true;
    int keyboardBrightness = 100;                            // percent
    QString keyboardColor = QStringLiteral("#ffffff");
    QString fanFailsafe = QStringLiteral("auto");            // auto | max
    QString fanMode = QStringLiteral("auto");                // auto | fixed | curve | max
    int fixedRpm1 = 3000;
    int fixedRpm2 = 3000;
    bool linkFans = true;
    QString fanUnit = QStringLiteral("rpm");                 // rpm | percent
    int cpuMaxTemp = 95;
    int gpuMaxTemp = 87;
    QString memoryPressureAction = QStringLiteral("notify"); // notify | limit | nothing
    bool showDropCaches = false;
    QString updateMode = QStringLiteral("full");             // full | selected
    QList<CurvePoint> fanCurve1{{40, 0}, {50, 20}, {60, 35}, {70, 50}, {80, 75}, {90, 100}};
    QList<CurvePoint> fanCurve2{{40, 0}, {50, 20}, {60, 35}, {70, 50}, {80, 75}, {90, 100}};
    bool operator==(const Settings &) const = default;
};

// Forces every value into the range the design allows.
Settings sanitized(Settings s);
QByteArray settingsToJson(const Settings &s);
Settings settingsFromJson(const QByteArray &json);
// Falls back to defaults for a missing or corrupt file, field by field.
Settings loadSettings(const QString &path);
bool saveSettings(const QString &path, const Settings &s);
