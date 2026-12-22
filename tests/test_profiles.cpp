#include "profiles.h"

#include <QtTest>

class TestProfiles : public QObject {
    Q_OBJECT
private slots:
    void comesWithThree() {
        const Settings s;
        QCOMPARE(s.profiles.size(), 3);
        QCOMPARE(s.profiles[0].name, "Ders");
        QCOMPARE(sanitized(s), s);
        QCOMPARE(settingsFromJson("{}").profiles, s.profiles);
        QCOMPARE(settingsFromJson("{\"profiles\":[]}").profiles.size(), 0); // all deleted stays deleted
    }
    void changesOnlyWhatIsChosen() {
        Settings s;
        s.cpuWattsBattery = 25;
        Profile p;
        p.name = "x";
        QCOMPARE(withProfile(s, p), s);
        p.fan = "fixed";
        p.fanRpm = 2500;
        p.watts = 45;
        Settings r = withProfile(s, p);
        QCOMPARE(r.fanMode, "fixed");
        QCOMPARE(r.fixedRpm2, 2500);
        QVERIFY(r.cpuLimit && r.cpuWatts == 45 && r.cpuWattsBattery == 25);
        QCOMPARE(r.keyboardColor, s.keyboardColor);
        p.watts = 20;
        QCOMPARE(withProfile(s, p).cpuWattsBattery, 20);
        p.watts = 0;
        QVERIFY(!withProfile(r, p).cpuLimit);
        p.light = "off";
        r = withProfile(s, p);
        QVERIFY(!r.keyboardOn && r.keyboardBrightness == s.keyboardBrightness);
    }
    void knowsWhichOneIsOn() {
        Settings s;
        QCOMPARE(activeProfile(s, "balanced"), -1);
        s = withProfile(s, s.profiles[2]);
        QCOMPARE(activeProfile(s, s.profiles[2].power), 2);
        QCOMPARE(activeProfile(s, "performance"), -1);
        s.fanMode = "max"; // changed by hand
        QCOMPARE(activeProfile(s, s.profiles[2].power), -1);
        s.profiles = {Profile{}}; // changes nothing, so it is never "on"
        QCOMPARE(activeProfile(s, "balanced"), -1);
    }
    void capturedOneIsOn() {
        Settings s;
        s.keyboardEffect = "cycle";
        s.cpuLimit = true;
        s.profiles = {capturedProfile("Benim", s, "balanced")};
        QCOMPARE(activeProfile(s, "balanced"), 0);
        QCOMPARE(settingsFromJson(settingsToJson(s)), s);
    }
    void badValuesAreCorrected() {
        Settings s;
        Profile p{" \n", "warp", "warp", 9, "blink", 0, "red", "disco", 500};
        s.profiles = QList<Profile>(9, p);
        const Settings r = sanitized(s);
        QCOMPARE(r.profiles.size(), kMaxProfiles);
        QCOMPARE(r.profiles[0], (Profile{"Profil", "", "", 2000, "", 10, "#ffffff", "none", 55}));
        p.watts = -7;
        s.profiles = {p};
        QCOMPARE(sanitized(s).profiles[0].watts, -1);
    }
};
QTEST_GUILESS_MAIN(TestProfiles)
#include "test_profiles.moc"
