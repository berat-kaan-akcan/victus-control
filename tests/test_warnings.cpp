#include "fixture.h"
#include "warnings.h"
#include <QJsonDocument>

class TestWarnings : public QObject {
    Q_OBJECT
    static constexpr qint64 kMinute = 60'000;
    // Feeds one temperature every five seconds and returns the first alarm.
    static std::optional<int> feed(HeatWarning &w, double temp, qint64 &now, int seconds)
    {
        std::optional<int> out;
        for (const qint64 end = now + seconds * 1000; now < end; now += 5000) {
            const auto a = w.alarm(temp, 90, now);
            out = out ? out : a;
        }
        return out;
    }
private slots:
    void heatHasToLast() {
        HeatWarning w;
        qint64 now = 0;
        QVERIFY(!feed(w, 96, now, 25));
        QVERIFY(!feed(w, 60, now, 60)); // a short peak
        QVERIFY(!feed(w, 89, now, 300));
        QCOMPARE(feed(w, 94, now, 60).value(), 90); // the average has to get there
    }
    void heatWavers() {
        HeatWarning w;
        std::optional<int> a;
        for (int i = 0; i < 8 && !a; ++i)
            a = w.alarm(i % 2 ? 97 : 85, 90, i * 5000);
        QVERIFY(a);
    }
    void heatSpeaksOnceUntilCooled() {
        HeatWarning w;
        qint64 now = 0;
        QCOMPARE(feed(w, 95, now, 60).value(), 95);
        QVERIFY(!feed(w, 95, now, 3600)); // one long job
        QVERIFY(!feed(w, 85, now, 60));
        QVERIFY(!feed(w, 95, now, 60)); // not cool in between
        QVERIFY(!feed(w, 70, now, 60));
        QVERIFY(feed(w, 95, now, 60));
        QVERIFY(!feed(w, 70, now, 60));
        QVERIFY(!feed(w, 95, now, 60)); // cooled, but the last one was minutes ago
    }
    void heatIgnoresTimeAsleep() {
        HeatWarning w;
        QVERIFY(!w.alarm(95, 90, 0));
        QVERIFY(!w.alarm(95, 90, 60 * kMinute));
        QVERIFY(!w.alarm(std::nullopt, 90, 60 * kMinute + 40'000));
        QVERIFY(!w.alarm(95, 90, 60 * kMinute + 45'000));
    }
    void batteryOncePerDischarge() {
        BatteryWarning w;
        QVERIFY(!w.alarm(21, false, 20));
        QVERIFY(w.alarm(20, false, 20));
        QVERIFY(!w.alarm(19, false, 20));
        QVERIFY(!w.alarm(19, true, 20)); // charging
        QVERIFY(w.alarm(19, false, 20));
        QVERIFY(!w.alarm(19, false, 15)); // a lower limit speaks for itself later
        QVERIFY(w.alarm(15, false, 15));
        QVERIFY(!w.alarm(std::nullopt, false, 15));
        QVERIFY(!w.alarm(10, std::nullopt, 15));
    }
    void idleGpu() {
        IdleGpuWarning w;
        const auto run = [&](qint64 from, qint64 to, int util) { // minutes; when it spoke, or -1
            for (qint64 t = from * kMinute; t < to * kMinute; t += 5000)
                if (w.due(true, false, 15, t) && w.alarm(util, t))
                    return t / kMinute;
            return qint64(-1);
        };
        QCOMPARE(run(0, 10, 0), -1);
        QVERIFY(!w.due(false, false, 15, 10 * kMinute)); // slept
        QCOMPARE(run(10, 25, 0), -1);
        QCOMPARE(run(25, 60, 0), 25);
        QCOMPARE(run(26, 120, 0), -1); // once
        QVERIFY(!w.due(false, false, 15, 120 * kMinute));
        QCOMPARE(run(120, 200, 40), -1); // working
        QCOMPARE(run(200, 240, 2), 210); // busy when last asked at 195
    }
    void idleGpuNeedsMoreThanOneLook() {
        IdleGpuWarning w;
        for (qint64 t = 0; t <= 15 * kMinute; t += kMinute)
            w.due(true, false, 15, t);
        QVERIFY(!w.alarm(0, 15 * kMinute));
        QVERIFY(!w.alarm(0, 15 * kMinute));
        QVERIFY(!w.alarm(std::nullopt, 15 * kMinute)); // no answer proves nothing
        QVERIFY(!w.due(true, false, 15, 16 * kMinute));
    }
    void idleGpuWithScreenOrAfterSuspend() {
        IdleGpuWarning w;
        for (qint64 t = 0; t < 60 * kMinute; t += kMinute)
            QVERIFY(!w.due(true, true, 15, t));
        QVERIFY(!w.due(true, false, 15, 60 * kMinute));
        QVERIFY(!w.due(true, false, 15, 600 * kMinute));
    }
    void ssdTellsOnlyNews() {
        constexpr qint64 kDay = 24 * 60 * kMinute;
        SsdWarning w;
        SsdHealth h;
        h.used = 12;
        QCOMPARE(w.alarm("a", h, 10, 0), "");
        h.mediaErrors = 2;
        QVERIFY(w.alarm("a", h, 10, 0).contains("2 veri hatası"));
        QCOMPARE(w.alarm("a", h, 10, 30 * kDay), ""); // the count never falls, so it would never stop
        QVERIFY(w.alarm("b", h, 10, 0).contains("2 veri hatası")); // another disk
        h.mediaErrors = 3;
        w = SsdWarning(QJsonDocument::fromJson(QJsonDocument(w.said()).toJson()).object()); // after a restart
        QVERIFY(w.alarm("a", h, 10, 31 * kDay).contains("3 veri hatası"));
        QCOMPARE(w.alarm("a", h, 10, 31 * kDay), "");
    }
    void ssdWear() {
        SsdWarning w;
        SsdHealth h;
        h.used = 89;
        QCOMPARE(w.alarm("a", h, 10, 0), "");
        h.used = 90;
        QVERIFY(w.alarm("a", h, 10, 0).contains("%10 kaldı"));
        h.used = 95;
        QCOMPARE(w.alarm("a", h, 10, 90 * 24 * 60 * kMinute), "");
        h.used = 100;
        QVERIFY(w.alarm("a", h, 10, 0).contains("ömrü doldurdu"));
        h.used = 120;
        QCOMPARE(w.alarm("a", h, 10, 0), "");
    }
    void ssdTroubleOnceADay() {
        SsdWarning w;
        SsdHealth h;
        h.warnings = QStringList{"spare", "temperature"};
        const QString both = w.alarm("a", h, 10, 0);
        QVERIFY(both.contains("yedek alanı") && both.contains("ısındı"));
        QCOMPARE(w.alarm("a", h, 10, 23 * 60 * kMinute), "");
        QVERIFY(!w.alarm("a", h, 10, 24 * 60 * kMinute).isEmpty());
    }
};
QTEST_GUILESS_MAIN(TestWarnings)
#include "test_warnings.moc"
