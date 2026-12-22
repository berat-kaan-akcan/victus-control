#include "charge.h"
#include "fixture.h"
#include "sysfs.h"

static const QString kMode = "sys/devices/platform/victus-battery/charge_mode";

class TestCharge : public QObject {
    Q_OBJECT
private slots:
    void keepsBetweenLimits() {
        Settings s; // 80 / 75
        ChargePolicy p;
        QVERIFY(!p.pause(s, 40));
        QVERIFY(!p.pause(s, 79));
        QVERIFY(p.pause(s, 80));
        QVERIFY(p.pause(s, 76)); // no topping up on the way down
        QVERIFY(!p.pause(s, 75));
        QVERIFY(!p.pause(s, 78));
        QVERIFY(p.pause(s, 81));
    }
    void startsPausedBetweenLimits() {
        ChargePolicy p;
        QVERIFY(p.pause(Settings(), 77));
    }
    void chargesWhenOffOrUnknown() {
        Settings s;
        ChargePolicy p;
        QVERIFY(!p.pause(s, std::nullopt));
        s.chargeLimitEnabled = false;
        QVERIFY(!p.pause(s, 95));
        s.chargeLimitEnabled = true;
        QVERIFY(p.pause(s, 95));
        s.chargeStop = 100;
        QVERIFY(!p.pause(s, 100));
    }
    void missingDriverIsNotAnError() {
        FakeRoot r;
        ChargeDevice d(r.path());
        QVERIFY(!d.present());
        QCOMPARE(d.apply(true), "");
        QVERIFY(!QFile::exists(r.path() + "/" + kMode));
    }
    void writesOnChangeAndCorrectsDrift() {
        FakeRoot r;
        const QString file = r.path() + "/" + kMode;
        r.write(kMode, "auto\n");
        ChargeDevice d(r.path());
        QCOMPARE(d.apply(true), "");
        QCOMPARE(slurp(file), "inhibit");
        r.write(kMode, "auto\n"); // the firmware forgot
        QCOMPARE(d.apply(true), "");
        QCOMPARE(slurp(file), "auto");
        QCOMPARE(d.apply(true, true), "");
        QCOMPARE(slurp(file), "inhibit");
        QCOMPARE(d.apply(false), "");
        QCOMPARE(slurp(file), "auto");
    }
};
QTEST_GUILESS_MAIN(TestCharge)
#include "test_charge.moc"
