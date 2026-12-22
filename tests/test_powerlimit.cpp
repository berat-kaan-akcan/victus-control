#include "fixture.h"
#include "powerlimit.h"
#include "sysfs.h"

static const QString kCap = "sys/class/powercap/";

class TestPowerLimit : public QObject {
    Q_OBJECT
    static void zone(FakeRoot &r, const QString &id, const QByteArray &name) {
        r.write(kCap + id + "/name", name + "\n");
        r.write(kCap + id + "/constraint_0_power_limit_uw", "115000000\n");
        r.write(kCap + id + "/constraint_1_power_limit_uw", "120000000\n");
    }
    static QByteArray limits(const FakeRoot &r, const QString &id) {
        const QString dir = r.path() + "/" + kCap + id;
        return slurp(dir + "/constraint_0_power_limit_uw") + ' ' + slurp(dir + "/constraint_1_power_limit_uw");
    }
private slots:
    void missing() {
        FakeRoot r;
        PowerLimit p(r.path(), r.path() + "/save");
        QVERIFY(!p.present());
        QCOMPARE(p.apply(45), "");
    }
    void setsAndRestores() {
        FakeRoot r;
        zone(r, "intel-rapl:0", "package-0");
        zone(r, "intel-rapl:0:0", "core");
        zone(r, "intel-rapl-mmio:0", "package-0");
        const QString save = r.path() + "/state/save";
        PowerLimit p(r.path(), save);
        QCOMPARE(p.apply({}), "");
        QCOMPARE(limits(r, "intel-rapl-mmio:0"), "115000000 120000000");
        QCOMPARE(p.apply(45), "");
        QCOMPARE(limits(r, "intel-rapl-mmio:0"), "45000000 56250000");
        QCOMPARE(limits(r, "intel-rapl:0"), "115000000 120000000"); // the firmware's own
        QCOMPARE(limits(r, "intel-rapl:0:0"), "115000000 120000000");
        QCOMPARE(p.apply(35), "");
        // After a crash another process has to know what was there before.
        QCOMPARE(PowerLimit(r.path(), save).apply({}), "");
        QCOMPARE(limits(r, "intel-rapl-mmio:0"), "115000000 120000000");
        QVERIFY(!QFile::exists(save));
    }
    void correctsForeignChanges() {
        FakeRoot r;
        zone(r, "intel-rapl:0", "package-0");
        PowerLimit p(r.path(), r.path() + "/save");
        p.apply(45);
        zone(r, "intel-rapl:0", "package-0");
        QCOMPARE(p.apply(45), "");
        QCOMPARE(limits(r, "intel-rapl:0"), "45000000 56250000");
    }
    void refusesToForgetTheOldValue() {
        FakeRoot r;
        zone(r, "intel-rapl:0", "package-0");
        PowerLimit p(r.path(), "/proc/nowhere/save");
        QVERIFY(!p.apply(45).isEmpty());
        QCOMPARE(limits(r, "intel-rapl:0"), "115000000 120000000");
    }
    void damagedSaveIsReported() {
        FakeRoot r;
        zone(r, "intel-rapl:0", "package-0");
        r.write("save", "nonsense");
        QVERIFY(!PowerLimit(r.path(), r.path() + "/save").apply({}).isEmpty());
        QCOMPARE(limits(r, "intel-rapl:0"), "115000000 120000000");
    }
};
QTEST_GUILESS_MAIN(TestPowerLimit)
#include "test_powerlimit.moc"
