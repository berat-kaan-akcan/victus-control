#include "fixture.h"
#include "sourcemodes.h"

static const QByteArray kConfig =
    "[AC][Display]\nDimDisplayIdleTimeoutSec=600\n\n[AC][Performance]\nPowerProfile=performance\n\n"
    "[Battery][Performance]\nPowerProfile=power-saver\n\n[LowBattery][Performance]\nPowerProfile=balanced\n";

static QByteArray text(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

class TestSourceModes : public QObject {
    Q_OBJECT
private slots:
    void reads() {
        FakeRoot r;
        r.write("powerdevilrc", kConfig);
        const SourceModes m = readSourceModes(r.path() + "/powerdevilrc");
        QCOMPARE(m.plugged, "performance");
        QCOMPARE(m.battery, "low-power");
    }
    void missingMeansUnchanged() {
        FakeRoot r;
        QCOMPARE(readSourceModes(r.path() + "/none"), SourceModes());
        r.write("powerdevilrc", "[AC][Performance]\nPowerProfile=\n[Battery][Performance]\nPowerProfile=turbo\n");
        QCOMPARE(readSourceModes(r.path() + "/powerdevilrc"), SourceModes());
    }
    void writesOnlyItsOwnKey() {
        FakeRoot r;
        const QString p = r.path() + "/powerdevilrc";
        r.write("powerdevilrc", kConfig);
        QCOMPARE(writeSourceMode(p, "battery", "balanced"), QString());
        QCOMPARE(readSourceModes(p), (SourceModes{"performance", "balanced"}));
        QCOMPARE(writeSourceMode(p, "plugged", "low-power"), QString());
        QCOMPARE(readSourceModes(p), (SourceModes{"low-power", "balanced"}));
        const QByteArray all = text(p);
        QVERIFY(all.contains("DimDisplayIdleTimeoutSec=600"));
        QVERIFY(all.contains("[AC][Performance]\nPowerProfile=power-saver")); // KDE's name for the quiet mode
    }
    void batteryAlsoCoversLowBattery() {
        // Unplugging below the low-battery level loads LowBattery directly, never Battery.
        FakeRoot r;
        const QString p = r.path() + "/powerdevilrc";
        r.write("powerdevilrc", "[AC][Performance]\nPowerProfile=performance\n");
        QCOMPARE(writeSourceMode(p, "battery", "low-power"), QString());
        QVERIFY(text(p).contains("[LowBattery][Performance]\nPowerProfile=power-saver"));
    }
    void batteryRefreshRate() {
        FakeRoot r;
        const QString p = r.path() + "/powerdevilrc";
        r.write("powerdevilrc", kConfig);
        QVERIFY(!readSourceModes(p).slowScreenOnBattery);
        QCOMPARE(writeSlowScreenOnBattery(p, true), QString());
        QVERIFY(readSourceModes(p).slowScreenOnBattery);
        QCOMPARE(text(p).count("1920x1080@60"), 2); // Battery and LowBattery
        QCOMPARE(text(p).count("1920x1080@144"), 1); // back to full speed on AC
        QCOMPARE(writeSlowScreenOnBattery(p, false), QString());
        QVERIFY(!readSourceModes(p).slowScreenOnBattery);
        QVERIFY(!text(p).contains("kscreen-doctor"));
        QCOMPARE(readSourceModes(p).plugged, "performance");
    }
    void keepsSomeoneElsesScript() {
        FakeRoot r;
        const QString p = r.path() + "/powerdevilrc";
        r.write("powerdevilrc", "[Battery][RunScript]\nProfileLoadCommand=/home/me/dim.sh\n");
        QVERIFY(!writeSlowScreenOnBattery(p, true).isEmpty());
        QVERIFY(text(p).contains("/home/me/dim.sh"));
        QVERIFY(!text(p).contains("kscreen-doctor"));
        QCOMPARE(writeSlowScreenOnBattery(p, false), QString());
        QVERIFY(text(p).contains("/home/me/dim.sh"));
    }
    void writesUnchanged() {
        FakeRoot r;
        const QString p = r.path() + "/powerdevilrc";
        r.write("powerdevilrc", kConfig);
        QCOMPARE(writeSourceMode(p, "battery", ""), QString());
        QCOMPARE(readSourceModes(p), (SourceModes{"performance", ""}));
    }
    void rejectsUnknownValues() {
        FakeRoot r;
        const QString p = r.path() + "/powerdevilrc";
        r.write("powerdevilrc", kConfig);
        QVERIFY(!writeSourceMode(p, "battery", "turbo").isEmpty());
        QVERIFY(!writeSourceMode(p, "solar", "balanced").isEmpty());
        QCOMPARE(readSourceModes(p), (SourceModes{"performance", "low-power"}));
    }
};
QTEST_GUILESS_MAIN(TestSourceModes)
#include "test_sourcemodes.moc"
