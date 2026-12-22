#include "settings.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <algorithm>

namespace {

void oneOf(QString &value, const QStringList &allowed)
{
    if (!allowed.contains(value))
        value = allowed.first();
}

QList<CurvePoint> sanitizedCurve(QList<CurvePoint> c)
{
    for (CurvePoint &p : c)
        p = {std::clamp(p.temp, 30, 100), std::clamp(p.percent, 0, 100)};
    std::stable_sort(c.begin(), c.end(), [](auto &a, auto &b) { return a.temp < b.temp; });
    c.erase(std::unique(c.begin(), c.end(), [](auto &a, auto &b) { return a.temp == b.temp; }), c.end());
    if (c.size() < 2)
        return Settings().fanCurve1;
    int previous = 0;
    for (CurvePoint &p : c) {
        // Hot parts always get at least 40 %, and a hotter part never gets less air.
        p.percent = std::max({p.percent, previous, p.temp >= 70 ? 40 : 0});
        previous = p.percent;
    }
    return c;
}

QStringList sanitizedNames(QStringList names)
{
    names.removeIf([](const QString &n) {
        return n.isEmpty() || n.size() > 200
            || std::any_of(n.begin(), n.end(), [](QChar c) { return c.category() == QChar::Other_Control; });
    });
    names.removeDuplicates();
    return names.mid(0, 50);
}

void readNames(const QJsonObject &o, const char *key, QStringList &out)
{
    for (const QJsonValue &v : o[key].toArray())
        out += v.toString();
}

QJsonArray curveToJson(const QList<CurvePoint> &c)
{
    QJsonArray a;
    for (const CurvePoint &p : c)
        a.append(QJsonArray{p.temp, p.percent});
    return a;
}

void readCurve(const QJsonObject &o, const char *key, QList<CurvePoint> &out)
{
    if (!o[key].isArray())
        return;
    QList<CurvePoint> c;
    for (const QJsonValue &v : o[key].toArray())
        c.append({v[0].toInt(-1), v[1].toInt(-1)});
    if (c.size() >= 2)
        out = c;
}

} // namespace

Settings sanitized(Settings s)
{
    s.chargeStop = std::clamp(s.chargeStop, 60, 100);
    s.chargeStart = std::clamp(s.chargeStart, s.chargeStop - 20, s.chargeStop - 2);
    s.cpuMaxTemp = std::clamp(s.cpuMaxTemp, 80, 95);
    s.gpuMaxTemp = std::clamp(s.gpuMaxTemp, 70, 87);
    s.keyboardBrightness = std::clamp(s.keyboardBrightness, 10, 100);
    static const QRegularExpression color("\\A#[0-9a-fA-F]{6}\\z");
    s.keyboardColor = color.match(s.keyboardColor).hasMatch() ? s.keyboardColor.toLower() : Settings().keyboardColor;
    oneOf(s.keyboardEffect, {"none", "breathe", "cycle", "temperature"});
    if (!QStringList{"slow", "fast"}.contains(s.keyboardSpeed))
        s.keyboardSpeed = "normal";
    oneOf(s.fanFailsafe, {"auto", "max"});
    oneOf(s.fanMode, {"auto", "fixed", "curve", "max"});
    oneOf(s.memoryPressureAction, {"notify", "limit", "nothing"});
    oneOf(s.fanUnit, {"rpm", "percent"});
    s.fixedRpm1 = std::clamp(s.fixedRpm1, 2000, 5800);
    s.fixedRpm2 = std::clamp(s.fixedRpm2, 2000, 5800);
    oneOf(s.updateMode, {"full", "selected"});
    oneOf(s.trayShows, {"temp", "logo"});
    s.cpuWatts = std::clamp(s.cpuWatts, 15, 55);
    s.cpuWattsBattery = std::clamp(s.cpuWattsBattery, 15, 55);
    s.gpuMaxMhz = std::clamp(s.gpuMaxMhz, 1000, 2500);
    oneOf(s.gameFan, {"keep", "fixed", "curve", "max"});
    s.gameApps = sanitizedNames(s.gameApps);
    s.notGames = sanitizedNames(s.notGames);
    s.fanCurve1 = sanitizedCurve(s.fanCurve1);
    s.fanCurve2 = sanitizedCurve(s.fanCurve2);
    return s;
}

Settings loadSettings(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? settingsFromJson(f.readAll()) : Settings();
}

Settings settingsFromJson(const QByteArray &json)
{
    Settings s;
    const QJsonObject o = QJsonDocument::fromJson(json).object();
    s.chargeLimitEnabled = o["chargeLimitEnabled"].toBool(s.chargeLimitEnabled);
    s.chargeStop = o["chargeStop"].toInt(s.chargeStop);
    s.chargeStart = o["chargeStart"].toInt(s.chargeStart);
    s.keyboardOn = o["keyboardOn"].toBool(s.keyboardOn);
    s.keyboardBrightness = o["keyboardBrightness"].toInt(s.keyboardBrightness);
    s.keyboardColor = o["keyboardColor"].toString(s.keyboardColor);
    s.keyboardEffect = o["keyboardEffect"].toString(s.keyboardEffect);
    s.keyboardSpeed = o["keyboardSpeed"].toString(s.keyboardSpeed);
    s.keyboardEffectOnBattery = o["keyboardEffectOnBattery"].toBool(s.keyboardEffectOnBattery);
    s.fanFailsafe = o["fanFailsafe"].toString(s.fanFailsafe);
    s.fanMode = o["fanMode"].toString(s.fanMode);
    s.fixedRpm1 = o["fixedRpm1"].toInt(s.fixedRpm1);
    s.fixedRpm2 = o["fixedRpm2"].toInt(s.fixedRpm2);
    s.linkFans = o["linkFans"].toBool(s.linkFans);
    s.fanUnit = o["fanUnit"].toString(s.fanUnit);
    s.cpuMaxTemp = o["cpuMaxTemp"].toInt(s.cpuMaxTemp);
    s.gpuMaxTemp = o["gpuMaxTemp"].toInt(s.gpuMaxTemp);
    s.memoryPressureAction = o["memoryPressureAction"].toString(s.memoryPressureAction);
    s.showDropCaches = o["showDropCaches"].toBool(s.showDropCaches);
    s.updateMode = o["updateMode"].toString(s.updateMode);
    s.trayIcon = o["trayIcon"].toBool(s.trayIcon);
    s.trayShows = o["trayShows"].toString(s.trayShows);
    s.cpuLimit = o["cpuLimit"].toBool(s.cpuLimit);
    s.cpuWatts = o["cpuWatts"].toInt(s.cpuWatts);
    s.cpuWattsBattery = o["cpuWattsBattery"].toInt(s.cpuWattsBattery);
    s.gpuLimit = o["gpuLimit"].toBool(s.gpuLimit);
    s.gpuMaxMhz = o["gpuMaxMhz"].toInt(s.gpuMaxMhz);
    s.gameMode = o["gameMode"].toBool(s.gameMode);
    s.gamePerformance = o["gamePerformance"].toBool(s.gamePerformance);
    s.gameFan = o["gameFan"].toString(s.gameFan);
    s.gameOnBattery = o["gameOnBattery"].toBool(s.gameOnBattery);
    s.gameNotify = o["gameNotify"].toBool(s.gameNotify);
    readNames(o, "gameApps", s.gameApps);
    readNames(o, "notGames", s.notGames);
    readCurve(o, "fanCurve1", s.fanCurve1);
    readCurve(o, "fanCurve2", s.fanCurve2);
    return sanitized(s);
}

QByteArray settingsToJson(const Settings &in)
{
    const Settings s = sanitized(in);
    const QJsonObject o{
        {"chargeLimitEnabled", s.chargeLimitEnabled},
        {"chargeStop", s.chargeStop},
        {"chargeStart", s.chargeStart},
        {"keyboardOn", s.keyboardOn},
        {"keyboardBrightness", s.keyboardBrightness},
        {"keyboardColor", s.keyboardColor},
        {"keyboardEffect", s.keyboardEffect},
        {"keyboardSpeed", s.keyboardSpeed},
        {"keyboardEffectOnBattery", s.keyboardEffectOnBattery},
        {"fanFailsafe", s.fanFailsafe},
        {"fanMode", s.fanMode},
        {"fixedRpm1", s.fixedRpm1},
        {"fixedRpm2", s.fixedRpm2},
        {"linkFans", s.linkFans},
        {"fanUnit", s.fanUnit},
        {"cpuMaxTemp", s.cpuMaxTemp},
        {"gpuMaxTemp", s.gpuMaxTemp},
        {"memoryPressureAction", s.memoryPressureAction},
        {"showDropCaches", s.showDropCaches},
        {"updateMode", s.updateMode},
        {"trayIcon", s.trayIcon},
        {"trayShows", s.trayShows},
        {"cpuLimit", s.cpuLimit},
        {"cpuWatts", s.cpuWatts},
        {"cpuWattsBattery", s.cpuWattsBattery},
        {"gpuLimit", s.gpuLimit},
        {"gpuMaxMhz", s.gpuMaxMhz},
        {"gameMode", s.gameMode},
        {"gamePerformance", s.gamePerformance},
        {"gameFan", s.gameFan},
        {"gameOnBattery", s.gameOnBattery},
        {"gameNotify", s.gameNotify},
        {"gameApps", QJsonArray::fromStringList(s.gameApps)},
        {"notGames", QJsonArray::fromStringList(s.notGames)},
        {"fanCurve1", curveToJson(s.fanCurve1)},
        {"fanCurve2", curveToJson(s.fanCurve2)},
    };
    return QJsonDocument(o).toJson();
}

bool saveSettings(const QString &path, const Settings &s)
{
    if (!QDir().mkpath(QFileInfo(path).path()))
        return false;
    QSaveFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(settingsToJson(s)) > 0 && f.commit();
}
