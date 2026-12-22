#include "fixture.h"
#include "memorylimits.h"
#include "sysfs.h"

class TestMemoryLimits : public QObject {
    Q_OBJECT
private slots:
    void dropInCoversLaterStarts() {
        QCOMPARE(limitDropIn("app-com.google.Chrome-850553.scope"), "app-com.google.Chrome-.scope.d");
        QCOMPARE(limitDropIn("app-antigravity\\x2dide-9.scope"), "app-antigravity\\x2dide-.scope.d");
        QCOMPARE(limitDropIn("app-google\\x2dchrome@d417.service"), "app-google\\x2dchrome@.service.d");
        QCOMPARE(limitDropIn("app-kate@autostart.service"), "app-kate@.service.d");
        QCOMPARE(limitDropIn("mount.service"), "mount.service.d");
        QCOMPARE(limitDropIn("odd.scope"), "odd.scope.d");
    }
    void writesReadsChangesRemoves() {
        FakeRoot r;
        const QStringList units{"app-chrome-1.scope", "app-chrome-2.scope", "app-gc@a.service"};
        QCOMPARE(writeMemoryLimit(r.path(), "Google Chrome", units, 3072), "");
        QCOMPARE(slurp(r.path() + "/app-chrome-.scope.d/50-victus-kontrol.conf"),
                 "# Victus Kontrol: Google Chrome\n[Scope]\nMemoryHigh=3072M");
        QVERIFY(slurp(r.path() + "/app-gc@.service.d/50-victus-kontrol.conf").contains("[Service]\nMemoryHigh=3072M"));
        QCOMPARE(readMemoryLimits(r.path()), (QList<MemoryLimit>{{"Google Chrome", 3072}}));
        // Changing a closed application must reach every file, and nothing goes below the floor.
        QCOMPARE(writeMemoryLimit(r.path(), "Google Chrome", {}, 10), "");
        QCOMPARE(readMemoryLimits(r.path()), (QList<MemoryLimit>{{"Google Chrome", kMinLimitMb}}));
        QVERIFY(slurp(r.path() + "/app-gc@.service.d/50-victus-kontrol.conf").contains("MemoryHigh=512M"));
        QCOMPARE(writeMemoryLimit(r.path(), "Google Chrome", {}, 0), "");
        QVERIFY(readMemoryLimits(r.path()).isEmpty());
        QVERIFY(QDir(r.path()).isEmpty());
    }
    void leavesOtherFilesAlone() {
        FakeRoot r;
        r.write("plasma.service.d/override.conf", "[Service]\nMemoryHigh=1G\n");
        QVERIFY(readMemoryLimits(r.path()).isEmpty());
        QCOMPARE(writeMemoryLimit(r.path(), "Plasma", {"plasma.service"}, 1024), "");
        QCOMPARE(writeMemoryLimit(r.path(), "Kate", {"app-kate-1.scope"}, 1024), "");
        QCOMPARE(writeMemoryLimit(r.path(), "Plasma", {}, 0), "");
        QCOMPARE(slurp(r.path() + "/plasma.service.d/override.conf"), "[Service]\nMemoryHigh=1G");
        QCOMPARE(readMemoryLimits(r.path()), (QList<MemoryLimit>{{"Kate", 1024}}));
    }
    void refusesUnknownAndForgedNames() {
        FakeRoot r;
        QVERIFY(!writeMemoryLimit(r.path(), "Nope", {}, 1024).isEmpty());
        QVERIFY(!writeMemoryLimit(r.path(), "", {"a.service"}, 1024).isEmpty());
        for (const QChar c : {u'\n', u'\r', u'\0', u'\x1b', u'\x85'})
            QVERIFY(!writeMemoryLimit(r.path(), QString("a") + c + "ExecStart=x", {"a.service"}, 1024).isEmpty());
        QVERIFY(QDir(r.path()).isEmpty());
    }
    void compressesInProportion() {
        FakeRoot r;
        r.write("a/memory.current", QByteArray::number(300 << 20));
        r.write("b/memory.current", QByteArray::number(100 << 20));
        r.write("a/memory.reclaim", "");
        r.write("b/memory.reclaim", "");
        const AppMemory app{"x", 400, 0, {r.path() + "/a", r.path() + "/b"}};
        compressMemory(app, 100);
        QCOMPARE(slurp(r.path() + "/a/memory.reclaim").toLongLong(), 75ll << 20);
        QCOMPARE(slurp(r.path() + "/b/memory.reclaim").toLongLong(), 25ll << 20);
        QCOMPARE(compressMemory({"gone", 0, 0, {r.path() + "/none"}}, 100), 0);
    }
    void limitCountsPerUnit() {
        FakeRoot r;
        r.write("a/memory.current", QByteArray::number(300 << 20));
        r.write("b/memory.current", QByteArray::number(100 << 20));
        r.write("a/memory.reclaim", "");
        r.write("b/memory.reclaim", "");
        compressToLimit({"x", 400, 0, {r.path() + "/a", r.path() + "/b"}}, 200);
        QCOMPARE(slurp(r.path() + "/a/memory.reclaim").toLongLong(), 100ll << 20);
        QCOMPARE(slurp(r.path() + "/b/memory.reclaim"), "");
    }
    void pressureAlarm() {
        PressurePolicy p;
        QVERIFY(!p.alarm(std::nullopt, 0));
        QVERIFY(!p.alarm(9.9, 0));
        QVERIFY(p.alarm(10.0, 0));
        QVERIFY(!p.alarm(50.0, 299'000)); // once, then quiet for five minutes
        QVERIFY(p.alarm(50.0, 300'000));
    }
    void readsPressure() {
        FakeRoot r;
        QVERIFY(!readMemoryPressure(r.path()));
        r.write("proc/pressure/memory", "some avg10=12.34 avg60=1.00 avg300=0.10 total=5\nfull avg10=9.00 avg60=0 avg300=0 total=1\n");
        QCOMPARE(readMemoryPressure(r.path()).value(), 12.34);
    }
};
QTEST_GUILESS_MAIN(TestMemoryLimits)
#include "test_memorylimits.moc"
