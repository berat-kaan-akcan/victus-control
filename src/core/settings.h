#pragma once
#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

struct CurvePoint {
    int temp = 0, percent = 0;
    bool operator==(const CurvePoint &) const = default;
};

constexpr int kMaxProfiles = 6;

// Several settings switched together. An empty choice leaves things as they are.
struct Profile {
    QString name;
    QString power;                                           // low-power | balanced | performance
    QString fan;                                             // auto | fixed | curve | max
    int fanRpm = 3000;
    QString light;                                           // off | on
    int brightness = 100;
    QString color = QStringLiteral("#ffffff");
    QString effect = QStringLiteral("none");
    int watts = -1;                                          // processor limit, 0 lifts it, -1 is no choice
    bool operator==(const Profile &) const = default;
};

struct Settings {
    bool chargeLimitEnabled = true;
    int chargeStop = 80;
    int chargeStart = 75;
    bool keyboardOn = true;
    int keyboardBrightness = 100;                            // percent
    QString keyboardColor = QStringLiteral("#ffffff");
    QString keyboardEffect = QStringLiteral("none");         // none | breathe | cycle | temperature
    QString keyboardSpeed = QStringLiteral("normal");        // slow | normal | fast
    bool keyboardEffectOnBattery = false;
    QString fanFailsafe = QStringLiteral("auto");            // auto | max
    QString fanMode = QStringLiteral("auto");                // auto | fixed | curve | max
    int fixedRpm1 = 3000;
    int fixedRpm2 = 3000;
    bool linkFans = true;
    QString fanUnit = QStringLiteral("rpm");                 // rpm | percent
    int cpuMaxTemp = 95;
    int gpuMaxTemp = 87;
    QString memoryPressureAction = QStringLiteral("notify"); // notify | limit | nothing
    bool showDropCaches = true;
    QString updateMode = QStringLiteral("full");             // full | selected
    bool trayIcon = true;
    QString trayShows = QStringLiteral("temp");              // temp | logo
    bool cpuLimit = false;
    int cpuWatts = 45;                                       // plugged in
    int cpuWattsBattery = 25;
    bool gpuLimit = false;
    int gpuMaxMhz = 2000;
    bool gameMode = true;
    bool gamePerformance = true;
    QString gameFan = QStringLiteral("keep");                // keep | fixed | curve | max
    bool gameOnBattery = false;
    bool gameNotify = true;
    bool warnHot = true;
    int warnHotTemp = 95;
    bool warnBattery = true;
    int warnBatteryPercent = 20;                             // KDE itself warns at 10
    bool warnGpu = true;                                     // awake without work
    int warnGpuMinutes = 15;
    bool warnSsd = true;                                     // trouble the disk reports
    int warnSsdHealth = 10;                                  // percent left
    QStringList gameApps, notGames;                          // names that override the automatic detection
    QList<CurvePoint> fanCurve1{{40, 0}, {50, 20}, {60, 35}, {70, 50}, {80, 75}, {90, 100}};
    QList<CurvePoint> fanCurve2{{40, 0}, {50, 20}, {60, 35}, {70, 50}, {80, 75}, {90, 100}};
    QList<Profile> profiles{{"Ders", "low-power", "auto", 3000, "on", 40, "#ffffff", "none", 35},
                            {"Oyun", "performance", "curve", 3000, "on", 100, "#ff0000", "none", 45},
                            {"Gece", "low-power", "auto", 3000, "off", 100, "#ffffff", "none", 25}};
    bool operator==(const Settings &) const = default;
};

// Whether anything asks for victus-memory to run.
bool watcherNeeded(const Settings &s);
// Forces every value into the range the design allows.
Settings sanitized(Settings s);
QByteArray settingsToJson(const Settings &s);
Settings settingsFromJson(const QByteArray &json);
// Falls back to defaults for a missing or corrupt file, field by field.
Settings loadSettings(const QString &path);
bool saveSettings(const QString &path, const Settings &s);
