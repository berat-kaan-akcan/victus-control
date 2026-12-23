#include "fixture.h"
#include "settings.h"

class TestSettings : public QObject {
    Q_OBJECT
private slots:
    void defaultsMatchSpec() {
        const Settings s;
        QVERIFY(s.chargeLimitEnabled);
        QCOMPARE(s.chargeStop, 80);
        QCOMPARE(s.chargeStart, 75);
        QVERIFY(s.keyboardOn);
        QCOMPARE(s.keyboardBrightness, 100);
        QCOMPARE(s.keyboardColor, "#ffffff");
        QCOMPARE(s.fanFailsafe, "auto");
        QCOMPARE(s.fanMode, "auto");
        QCOMPARE(s.cpuMaxTemp, 95);
        QCOMPARE(s.gpuMaxTemp, 87);
        QCOMPARE(s.memoryPressureAction, "notify");
        QVERIFY(s.showDropCaches);
        QCOMPARE(s.updateMode, "full");
        QVERIFY(s.gameMode && s.gamePerformance && s.gameNotify && !s.gameOnBattery);
        QCOMPARE(s.gameFan, "keep");
        QVERIFY(!s.cpuLimit && !s.gpuLimit);
        QVERIFY(s.warnHot && s.warnBattery && s.warnGpu && s.warnSsd);
        QCOMPARE(s.warnSsdHealth, 10);
        QCOMPARE(s.warnBatteryPercent, 20);
        QCOMPARE(sanitized(s), s);
    }
    void gameSettingsSurviveAndAreChecked() {
        Settings s;
        s.gameMode = s.gamePerformance = s.gameNotify = false;
        s.gameOnBattery = true;
        s.gameFan = "max";
        s.gameApps = {"Blender", "Ünlü Oyun", "Blender", "", "bad\nname", QString(300, 'x')};
        s.notGames = {"DOOM"};
        const Settings r = settingsFromJson(settingsToJson(s));
        QCOMPARE(r.gameApps, QStringList({"Blender", "Ünlü Oyun"}));
        QCOMPARE(r, sanitized(s));
        s.gameFan = "warp";
        QCOMPARE(sanitized(s).gameFan, "keep");
    }
    void warningsSurviveAndAreChecked() {
        Settings s;
        s.warnHot = s.warnBattery = s.warnGpu = s.warnSsd = false;
        s.warnSsdHealth = 25;
        s.warnHotTemp = 85;
        s.warnBatteryPercent = 30;
        s.warnGpuMinutes = 25;
        QCOMPARE(settingsFromJson(settingsToJson(s)), s);
        s.warnHotTemp = 300;
        s.warnBatteryPercent = 0;
        s.warnGpuMinutes = 0;
        s.warnSsdHealth = 0;
        const Settings r = sanitized(s);
        QVERIFY(r.warnHotTemp == 95 && r.warnBatteryPercent == 15 && r.warnGpuMinutes == 5 && r.warnSsdHealth == 5);
    }
    void watcherRunsOnlyWhenAsked() {
        Settings s;
        s.gameMode = s.warnHot = s.warnBattery = s.warnGpu = s.warnSsd = false;
        s.memoryPressureAction = "nothing";
        QVERIFY(!watcherNeeded(s));
        for (bool Settings::*one : {&Settings::gameMode, &Settings::warnHot, &Settings::warnBattery, &Settings::warnGpu, &Settings::warnSsd}) {
            Settings t = s;
            t.*one = true;
            QVERIFY(watcherNeeded(t));
        }
        s.memoryPressureAction = "limit";
        QVERIFY(watcherNeeded(s));
    }
    void clampsOutOfRange() {
        Settings s;
        s.cpuMaxTemp = 120;
        s.gpuMaxTemp = 20;
        s.chargeStop = 10;
        s.fanFailsafe = "off";
        s.fixedRpm1 = 0;
        s.fixedRpm2 = 9000;
        const Settings c = sanitized(s);
        QCOMPARE(c.cpuMaxTemp, 95);
        QCOMPARE(c.gpuMaxTemp, 70);
        QCOMPARE(c.chargeStop, 60);
        QCOMPARE(c.fanFailsafe, "auto");
        QCOMPARE(c.fixedRpm1, 2000);
        QCOMPARE(c.fixedRpm2, 5800);
    }
    void keyboardColorIsStrict() {
        Settings s;
        s.keyboardBrightness = 0;
        for (const QString bad : {"red", "#12345", "#1234567", "#12345g", "#123456\n", ""}) {
            s.keyboardColor = bad;
            QCOMPARE(sanitized(s).keyboardColor, "#ffffff");
        }
        s.keyboardColor = "#FF8800";
        QCOMPARE(sanitized(s).keyboardColor, "#ff8800");
        QCOMPARE(sanitized(s).keyboardBrightness, 10);
    }
    void keyboardEffectSurvivesAndIsChecked() {
        QCOMPARE(Settings().keyboardEffect, "none");
        QVERIFY(!Settings().keyboardEffectOnBattery);
        Settings s;
        s.keyboardEffect = "breathe";
        s.keyboardSpeed = "slow";
        s.keyboardEffectOnBattery = true;
        QCOMPARE(settingsFromJson(settingsToJson(s)), s);
        s.keyboardEffect = "disco";
        s.keyboardSpeed = "warp";
        QCOMPARE(sanitized(s).keyboardEffect, "none");
        QCOMPARE(sanitized(s).keyboardSpeed, "normal");
    }
    void startStaysBelowStop() {
        Settings s;
        s.chargeStop = 80;
        s.chargeStart = 90;
        QCOMPARE(sanitized(s).chargeStart, 78);
        s.chargeStart = 10;
        QCOMPARE(sanitized(s).chargeStart, 60);
    }
    void powerLimitsStayInRange() {
        Settings s;
        s.cpuLimit = s.gpuLimit = true;
        s.cpuWatts = 500;
        s.cpuWattsBattery = 1;
        s.gpuMaxMhz = 10;
        const Settings r = settingsFromJson(settingsToJson(s));
        QCOMPARE(r.cpuWatts, 55);
        QCOMPARE(r.cpuWattsBattery, 15);
        QCOMPARE(r.gpuMaxMhz, 1000);
        QVERIFY(r.cpuLimit && r.gpuLimit);
    }
    void corruptFileGivesDefaults() {
        FakeRoot r;
        QCOMPARE(loadSettings(r.path() + "/none.json"), Settings());
        r.write("bad.json", "{\"cpuMaxTemp\": 9");
        QCOMPARE(loadSettings(r.path() + "/bad.json"), Settings());
        r.write("types.json", "{\"cpuMaxTemp\": \"hot\", \"fanCurve1\": 5, \"gpuMaxTemp\": 80}");
        const Settings s = loadSettings(r.path() + "/types.json");
        QCOMPARE(s.cpuMaxTemp, 95);
        QCOMPARE(s.gpuMaxTemp, 80);
        QCOMPARE(s.fanCurve1, Settings().fanCurve1);
    }
    void curveFloor() {
        Settings s;
        s.fanCurve1 = {{40, 0}, {55, 10}, {65, 20}, {75, 25}, {85, 30}, {95, 35}};
        const auto c = sanitized(s).fanCurve1;
        for (const auto &p : c)
            if (p.temp >= 70)
                QVERIFY(p.percent >= 40);
        QCOMPARE(c[0].percent, 0);
    }
    void curveIsMonotonic() {
        Settings s;
        s.fanCurve2 = {{85, 50}, {40, 60}, {55, 20}, {65, 45}, {75, 300}, {95, 10}};
        const auto c = sanitized(s).fanCurve2;
        for (int i = 1; i < c.size(); ++i) {
            QVERIFY(c[i].temp > c[i - 1].temp);
            QVERIFY(c[i].percent >= c[i - 1].percent);
            QVERIFY(c[i].percent <= 100);
        }
    }
    void roundTrip() {
        FakeRoot r;
        Settings s;
        s.chargeStop = 70;
        s.chargeStart = 60;
        s.showDropCaches = false;
        s.keyboardOn = false;
        s.keyboardBrightness = 40;
        s.keyboardColor = "#00ff7f";
        s.updateMode = "selected";
        s.fanMode = "fixed";
        s.fixedRpm1 = 3400;
        s.linkFans = false;
        s.fanUnit = "percent";
        s.fanCurve1[2].percent = 44;
        const QString p = r.path() + "/new/dir/settings.json";
        QVERIFY(saveSettings(p, s));
        QCOMPARE(loadSettings(p), sanitized(s));
        QCOMPARE(loadSettings(p).fanCurve1[2].percent, 44);
    }
};
QTEST_GUILESS_MAIN(TestSettings)
#include "test_settings.moc"
