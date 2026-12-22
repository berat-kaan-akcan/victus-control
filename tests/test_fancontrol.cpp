#include "fancontrol.h"
#include "fixture.h"
#include "sysfs.h"

static const QString kHp = "sys/class/hwmon/hwmon4/";


static Settings with(const QString &mode)
{
    Settings s;
    s.fanMode = mode;
    return s;
}

class TestFanControl : public QObject {
    Q_OBJECT
private slots:
    void conversions() {
        QCOMPARE(rpmFromPercent(100), 5800);
        QCOMPARE(rpmFromPercent(50), 2900);
        QCOMPARE(percentFromRpm(5800), 100);
        QCOMPARE(pwmFromRpm(5800), 255);
        // The driver rounds down to whole hundreds, so every step must survive the round trip.
        for (int rpm = 0; rpm <= 5800; rpm += 100)
            QCOMPARE(pwmFromRpm(rpm) * 58 / 255 * 100, rpm);
    }
    void curveInterpolates() {
        const QList<CurvePoint> c{{40, 0}, {60, 40}, {90, 100}};
        QCOMPARE(curveAt(c, 20), 0.0);
        QCOMPARE(curveAt(c, 50), 20.0);
        QCOMPARE(curveAt(c, 75), 70.0);
        QCOMPARE(curveAt(c, 99), 100.0);
    }
    void autoAndMax() {
        QCOMPARE(FanPolicy().decide(with("auto"), 50, {}).mode, FanCommand::Auto);
        QCOMPARE(FanPolicy().decide(with("max"), 50, {}).mode, FanCommand::Max);
    }
    void fixedRpm() {
        Settings s = with("fixed");
        s.fixedRpm1 = 3200;
        s.fixedRpm2 = 3500;
        const FanCommand c = FanPolicy().decide(s, 50, {});
        QCOMPARE(c.mode, FanCommand::Manual);
        QCOMPARE(c.rpm1, 3200);
        QCOMPARE(c.rpm2, 3500);
    }
    void fixedRpmStillCoolsWhenHot() {
        Settings s = with("fixed");
        s.fixedRpm1 = s.fixedRpm2 = 2000;
        const FanCommand c = FanPolicy().decide(s, 75, {});
        QCOMPARE(c.rpm1, 2400); // 40 % of 5800, rounded up to a whole hundred
    }
    void curveUsesTheHotterPart() {
        const FanCommand c = FanPolicy().decide(with("curve"), 45, 80);
        QCOMPARE(c.rpm1, 4400); // 75 % of 5800
    }
    // The same reading for a while; returns the last decision.
    static FanCommand steady(FanPolicy &p, const Settings &s, double temp, int rpm, int seconds = 120) {
        FanCommand c;
        for (int i = 0; i < seconds; i += 2)
            c = p.decide(s, temp, {}, rpm);
        return c;
    }
    void autoNeverLeavesAHotComputerWithoutFans() {
        Settings s;
        FanPolicy p;
        QCOMPARE(steady(p, s, 70, 0).mode, FanCommand::Auto);    // cool enough for resting fans
        QCOMPARE(steady(p, s, 85, 3900).mode, FanCommand::Auto); // the firmware is doing its job
        QCOMPARE(p.decide(s, 85, {}, 0).reason, "handover");
        QVERIFY(steady(p, s, 80, 0).rpm1 >= 4400);
        QCOMPARE(steady(p, s, 65, 3000).mode, FanCommand::Manual); // it would be hot again within two minutes
        QCOMPARE(steady(p, s, 50, 3000).mode, FanCommand::Auto);
        QCOMPARE(steady(p, s, 62, 0).mode, FanCommand::Auto);
        QCOMPARE(steady(p, s, 88, 0, 30).mode, FanCommand::Manual); // real heat is noticed within half a minute
    }
    void shortSpikesDoNotSwitchTheFans() {
        Settings s;
        FanPolicy p;
        for (int i = 0; i < 300; ++i)
            QCOMPARE(p.decide(s, i % 6 == 0 ? 84 : 58, {}, 0).mode, FanCommand::Auto);
    }
    void overheatInAutoDoesNotLoop() {
        Settings s;
        FanPolicy p;
        steady(p, s, 80, 2000);
        QCOMPARE(p.decide(s, 95, {}, 2000).mode, FanCommand::Max);
        QCOMPARE(p.decide(s, 80, {}, 5000).mode, FanCommand::Manual); // used to be Auto, which stopped the fans
        QCOMPARE(steady(p, s, 52, 3000).mode, FanCommand::Auto);
    }
    void returningToAutoWaitsUntilCool() {
        Settings s;
        FanPolicy p;
        s.fanMode = "max";
        steady(p, s, 80, 5000);
        s.fanMode = "auto";
        QCOMPARE(p.decide(s, 58, {}, 5000).reason, "handover");
        s.fanMode = "max";
        steady(p, s, 50, 5000);
        s.fanMode = "auto";
        QCOMPARE(p.decide(s, 50, {}, 5000).mode, FanCommand::Auto);
    }
    void autoIsNotRepeatedToTheFirmware() {
        FakeRoot r;
        r.write("sys/class/hwmon/hwmon4/name", "hp\n");
        r.write("sys/class/hwmon/hwmon4/pwm1_enable", "2\n");
        FanDevice d(r.path());
        QCOMPARE(d.apply({}), "");
        QFile f(r.path() + "/sys/class/hwmon/hwmon4/pwm1_enable");
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), "2\n"); // untouched, a write would have dropped the newline
    }
    void missingSensorFallsBackToAuto() {
        for (const char *mode : {"fixed", "curve"}) {
            const FanCommand c = FanPolicy().decide(with(mode), {}, 50);
            QCOMPARE(c.mode, FanCommand::Auto);
            QCOMPARE(c.reason, "no-sensor");
        }
    }
    void overheatForcesMaxUntilCooled() {
        for (const char *mode : {"auto", "fixed", "curve"}) {
            FanPolicy p;
            const Settings s = with(mode);
            QCOMPARE(p.decide(s, 95, {}).mode, FanCommand::Max);
            QCOMPARE(p.decide(s, 86, {}).reason, "overheat");
            QVERIFY(p.decide(s, 85, {}).mode != FanCommand::Max);
            QCOMPARE(p.decide(s, 60, 87).mode, FanCommand::Max);
            QCOMPARE(p.decide(s, 60, 78).mode, FanCommand::Max);
            QVERIFY(p.decide(s, 60, 77).mode != FanCommand::Max);
        }
    }
    void curveIgnoresSmallDrops() {
        FanPolicy p;
        const Settings s = with("curve");
        const int hot = p.decide(s, 70, {}).rpm1;
        QCOMPARE(p.decide(s, 68, {}).rpm1, hot);
        QVERIFY(p.decide(s, 66, {}).rpm1 < hot);
        QVERIFY(p.decide(s, 72, {}).rpm1 > hot);
    }
    void writesManualThenSpeeds() {
        FakeRoot r;
        r.write(kHp + "name", "hp\n");
        r.write(kHp + "pwm1_enable", "2\n");
        r.write(kHp + "pwm1", "96\n");
        r.write(kHp + "pwm2", "101\n");
        FanDevice d(r.path());
        QVERIFY(d.present());
        QCOMPARE(d.apply({FanCommand::Manual, 3200, 3500, {}}), QString());
        QCOMPARE(slurp(r.path() + "/" + kHp + "pwm1_enable"), "1");
        QCOMPARE(slurp(r.path() + "/" + kHp + "pwm1"), QByteArray::number(pwmFromRpm(3200)));
        QCOMPARE(slurp(r.path() + "/" + kHp + "pwm2"), QByteArray::number(pwmFromRpm(3500)));
        QCOMPARE(d.apply({FanCommand::Auto, 0, 0, {}}), QString());
        QCOMPARE(slurp(r.path() + "/" + kHp + "pwm1_enable"), "2");
    }
    void unchangedCommandIsNotRewritten() {
        FakeRoot r;
        r.write(kHp + "name", "hp\n");
        r.write(kHp + "pwm1_enable", "2\n");
        FanDevice d(r.path());
        d.apply({FanCommand::Max, 0, 0, {}});
        r.write(kHp + "pwm1_enable", "7\n");
        d.apply({FanCommand::Max, 0, 0, {}});
        QCOMPARE(slurp(r.path() + "/" + kHp + "pwm1_enable"), "7");
        d.forget();
        d.apply({FanCommand::Max, 0, 0, {}});
        QCOMPARE(slurp(r.path() + "/" + kHp + "pwm1_enable"), "0");
    }
    void failureReturnsFansToAuto() {
        FakeRoot r;
        r.write(kHp + "name", "hp\n");
        r.write(kHp + "pwm1_enable", "2\n"); // pwm1 is missing, so setting a speed must fail
        FanDevice d(r.path());
        QVERIFY(!d.apply({FanCommand::Manual, 3000, 3000, {}}).isEmpty());
        QCOMPARE(slurp(r.path() + "/" + kHp + "pwm1_enable"), "2");
    }
    void noDevice() {
        FakeRoot r;
        FanDevice d(r.path());
        QVERIFY(!d.present());
        QVERIFY(!d.apply({FanCommand::Max, 0, 0, {}}).isEmpty());
    }
};
QTEST_GUILESS_MAIN(TestFanControl)
#include "test_fancontrol.moc"
