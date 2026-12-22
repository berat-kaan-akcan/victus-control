#include "lighteffect.h"

#include <QtTest>

static int red(int c) { return c >> 16; }
static int green(int c) { return c >> 8 & 255; }
static int blue(int c) { return c & 255; }

class TestLightEffect : public QObject {
    Q_OBJECT
private slots:
    void steadyLightIsTheChosenColour() {
        Settings s;
        s.keyboardColor = "#ff8001";
        QCOMPARE(LightEffect().color(s, "none", 3, 80), 0xff8001);
        QCOMPARE(LightEffect::frameMs("none"), 0);
    }
    void stopsOnBatteryUnlessAsked() {
        Settings s;
        s.keyboardEffect = "cycle";
        QCOMPARE(LightEffect::active(s, true), "cycle");
        QCOMPARE(LightEffect::active(s, false), "none");
        s.keyboardEffectOnBattery = true;
        QCOMPARE(LightEffect::active(s, false), "cycle");
        s.keyboardOn = false;
        QCOMPARE(LightEffect::active(s, true), "none");
    }
    void breathesInTheChosenColour() {
        Settings s;
        s.keyboardColor = "#ff8000";
        s.keyboardSpeed = "normal"; // 5 s
        LightEffect e;
        QCOMPARE(e.color(s, "breathe", 0, {}), 0xff8000);
        const int dim = e.color(s, "breathe", 2.5, {});
        QVERIFY(red(dim) > 0 && red(dim) < 20 && blue(dim) == 0);
        QCOMPARE(e.color(s, "breathe", 5, {}), 0xff8000);
        s.keyboardSpeed = "fast"; // 3 s
        QCOMPARE(e.color(s, "breathe", 3, {}), 0xff8000);
        // Small steps only, or it would flicker.
        for (double t = 0; t < 3; t += 0.05)
            QVERIFY(std::abs(red(e.color(s, "breathe", t + 0.05, {})) - red(e.color(s, "breathe", t, {}))) < 22);
    }
    void cyclesThroughAllColours() {
        Settings s;
        s.keyboardSpeed = "normal"; // 30 s
        LightEffect e;
        QCOMPARE(e.color(s, "cycle", 0, {}), 0xff0000);
        QCOMPARE(e.color(s, "cycle", 5, {}), 0xffff00);
        QCOMPARE(e.color(s, "cycle", 10, {}), 0x00ff00);
        QCOMPARE(e.color(s, "cycle", 20, {}), 0x0000ff);
        QCOMPARE(e.color(s, "cycle", 30, {}), 0xff0000);
        QCOMPARE(e.color(s, "cycle", 30 * 1000 + 10, {}), 0x00ff00);
    }
    void temperatureGoesFromBlueToRed() {
        const Settings s;
        const int cold = LightEffect().color(s, "temperature", 0, 30);
        QVERIFY(blue(cold) == 255 && red(cold) == 0);
        const int warm = LightEffect().color(s, "temperature", 0, 66);
        QVERIFY(green(warm) == 255 && red(warm) < 60 && blue(warm) < 60);
        QCOMPARE(LightEffect().color(s, "temperature", 0, 99), 0xff0000);
    }
    void temperatureFollowsWithoutJumping() {
        const Settings s;
        LightEffect e;
        const int before = e.color(s, "temperature", 0, 45);
        const int next = e.color(s, "temperature", 0.2, 90);
        QVERIFY(before != next && blue(next) == 255);
        int last = 0;
        for (double t = 0.4; t < 20; t += 0.2)
            last = e.color(s, "temperature", t, 90);
        QVERIFY(red(last) == 255 && green(last) < 3);
    }
    void lostSensorShowsTheChosenColour() {
        QCOMPARE(LightEffect().color(Settings(), "temperature", 0, {}), 0xffffff);
    }
};
QTEST_GUILESS_MAIN(TestLightEffect)
#include "test_lighteffect.moc"
