#include "battery.h"
#include "fixture.h"
#include <cmath>

using P = HistoryPoint;

class TestBattery : public QObject {
    Q_OBJECT
private slots:
    void cropsAndFillsTheEdges() {
        // Newest first and with an unknown line, as UPower hands it out.
        const QList<P> raw{{900, 60, P::Discharging}, {500, 0, P::Unknown}, {400, 70, P::Discharging}, {100, 80, P::Charging}, {50, 79, P::Charging}};
        QCOMPARE(cropped(raw, 200, 1000), (QList<P>{{200, 80, P::Charging}, {400, 70, P::Discharging}, {900, 60, P::Discharging}, {1000, 60, P::Discharging}}));
        QCOMPARE(cropped(raw, 0, 60), (QList<P>{{50, 79, P::Charging}, {60, 79, P::Charging}}));
        QVERIFY(cropped({}, 0, 100).isEmpty());
        QVERIFY(cropped(raw, 0, 40).isEmpty());
    }
    void restsBetweenDistantChanges() {
        const auto times = [](double next, qint64 after) {
            QList<qint64> out;
            for (const P &p : cropped({{0, 80, P::Charging}, {after, next, P::Charging}}, 0, after))
                out += p.time;
            return out;
        };
        QCOMPARE(times(81, 9000), (QList<qint64>{0, 8820, 9000}));
        QCOMPARE(times(79, 9000), (QList<qint64>{0, 8820, 9000}));
        QCOMPARE(times(95, 9000), (QList<qint64>{0, 9000})); // charged while it was off
        QCOMPARE(times(81, 600), (QList<qint64>{0, 600}));
    }
    void averagesOnlyTimeOnBattery() {
        const QList<P> raw{{0, 40, P::Charging}, {30, 10, P::Discharging}, {60, 20, P::Discharging}, {90, 50, P::Charging}};
        QCOMPARE(averageWatts(raw, 0, 200, 60), std::optional(15.0));
        QVERIFY(!averageWatts(raw, 0, 200, 61));
        QVERIFY(!averageWatts({}, 0, 200, 0));
        // Eight hours of sleep count as two minutes at the most.
        QCOMPARE(averageWatts({{0, 10, P::Discharging}, {28800, 20, P::Discharging}}, 0, 28920, 0), std::optional(15.0));
    }
    void smoothsJumps() {
        SmoothWatts w;
        QVERIFY(!w.value());
        w.add(0, 2);
        QVERIFY(!w.value());
        w.add(90, 0);
        w.add(10, 2); // the first reading must not outweigh the others
        QCOMPARE(w.value(), std::optional(10.0));
        for (int i = 0; i < 60; ++i)
            w.add(10, 2);
        w.add(60, 2); // opening a program
        QVERIFY(*w.value() < 11);
        for (int i = 0; i < 300; ++i)
            w.add(20, 2);
        QVERIFY(qAbs(*w.value() - 20) < 0.1);
    }
    void remainingTime() {
        QCOMPARE(minutesFor(50, 15), std::optional(200));
        QVERIFY(!minutesFor(50, std::nullopt) && !minutesFor(50, 0.1) && !minutesFor(0, 15) && !minutesFor(-1, 15) && !minutesFor(50, 0.51));
        QCOMPARE(durationText(200), "3 sa 20 dk");
        QCOMPARE(durationText(120), "2 sa");
        QCOMPARE(durationText(45), "45 dk");
        QCOMPARE(durationText(0), "0 dk");
    }
    void clockFollowsTheSource() {
        Snapshot s;
        s.batteryStatus = "Discharging";
        s.batteryWh = 40;
        s.batteryFullWh = 50;
        BatteryClock c;
        c.read(s, 0);
        QVERIFY(!c.minutes(80));
        s.batteryWatts = 40; // the window is just opening
        c.read(s, 2);
        QCOMPARE(c.minutes(80), std::optional(60));
        c.expect(10);
        QCOMPARE(c.minutes(80), std::optional(240));
        s.batteryWatts = 10;
        for (int i = 0; i < 60; ++i)
            c.read(s, 2);
        c.expect(40); // knows better by now
        QCOMPARE(c.minutes(80), std::optional(240));
        s.batteryStatus = "Charging";
        s.batteryWh = 30;
        s.batteryWatts = 20;
        c.read(s, 2);
        QVERIFY(!c.minutes(80)); // not yet: the reading still has to settle
        for (int i = 0; i < 24; ++i)
            c.read(s, 2);
        QCOMPARE(c.minutes(80), std::optional(30));
        QCOMPARE(c.minutes(100), std::optional(60));
        QVERIFY(!c.minutes(50));
        s.batteryStatus = "Not charging";
        c.read(s, 2);
        QVERIFY(!c.minutes(80) && !c.watts());
    }
    void unpluggingDoesNotMislead_data() {
        QTest::addColumn<double>("first");
        QTest::addColumn<int>("step");
        QTest::newRow("window, starts low") << 0.0 << 2;
        QTest::newRow("window, starts high") << 32.0 << 2;
        QTest::newRow("icon, starts low") << 0.0 << 15;
        QTest::newRow("icon, starts high") << 32.0 << 15;
    }
    // As measured: the reading creeps from anywhere to the real 14 W.
    void unpluggingDoesNotMislead() {
        QFETCH(double, first);
        QFETCH(int, step);
        Snapshot s;
        s.batteryStatus = "Not charging";
        s.batteryWh = 49;
        BatteryClock c;
        c.read(s, step);
        s.batteryStatus = "Discharging"; // 14 W: 210 minutes
        for (int t = 0; t < 300; t += step) {
            s.batteryWatts = 14 + (first - 14) * std::exp(-t / 25.0);
            c.read(s, step);
            if (const auto m = c.minutes(80))
                QVERIFY2(qAbs(*m - 210) < 45, qPrintable(QString("%1 min after %2 s").arg(*m).arg(t)));
            else
                QVERIFY(t < 75);
        }
        QVERIFY(qAbs(*c.minutes(80) - 210) < 12);
        s.batteryStatus = "Not charging";
        c.read(s, step);
        s.batteryStatus = "Discharging";
        c.read(s, step);
        c.expect(12.4); // the usual use bridges the first seconds
        QCOMPARE(c.minutes(80), std::optional(237));
    }
    void recordsHealthOnceADay() {
        FakeRoot r;
        const QString path = r.path() + "/health";
        const QDate day(2026, 12, 23);
        QVERIFY(readHealth(path).isEmpty());
        QVERIFY(recordHealth(path, {day, 52.94, 70.07}));
        QVERIFY(recordHealth(path, {day, 50, 70.07}));
        QVERIFY(recordHealth(path, {day.addDays(-3), 50, 70.07})); // the clock went back
        QCOMPARE(readHealth(path).size(), 1);
        QVERIFY(!recordHealth(path, {day.addDays(1), 0, 70.07}));
        QFile f(path);
        QVERIFY(f.open(QIODevice::Append));
        f.write("2026-12-2"); // power cut
        f.close();
        QVERIFY(recordHealth(path, {day.addDays(2), 52.5, 70.07}));
        const auto all = readHealth(path);
        QCOMPARE(all.size(), 2);
        QCOMPARE(all.last().day, day.addDays(2));
        QVERIFY(qAbs(all.first().percent() - 75.55) < 0.01);
    }
};
QTEST_APPLESS_MAIN(TestBattery)
#include "test_battery.moc"
