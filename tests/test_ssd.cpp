#include "fixture.h"
#include "ssd.h"

class TestSsd : public QObject {
    Q_OBJECT
    static QVariantMap attributes() {
        return {{"percent_used", QVariant::fromValue(uchar(12))}, {"avail_spare", QVariant::fromValue(uchar(100))},
                {"spare_thresh", QVariant::fromValue(uchar(5))}, {"total_data_written", 18036807680000ull},
                {"total_data_read", 26916614656000ull}, {"power_cycles", 760ull}, {"unsafe_shutdowns", 39ull},
                {"media_errors", 0ull}, {"wctemp", QVariant::fromValue(ushort(357))}, {"warning_temp_time", 2u}, {"critical_temp_time", 1u}};
    }
    static QVariantMap properties() {
        return {{"SmartTemperature", QVariant::fromValue(ushort(320))}, {"SmartPowerOnHours", 3707ull}, {"SmartCriticalWarning", QStringList()}};
    }
private slots:
    void reads() {
        const auto h = readSsdHealth(attributes(), properties());
        QVERIFY(h);
        QCOMPARE(h->percent(), 88);
        QCOMPARE(h->temp.value(), 47);
        QCOMPARE(h->warnTemp.value(), 84);
        QCOMPARE(h->written, 18036807680000);
        QCOMPARE(h->hours, 3707);
        QCOMPARE(h->hotMinutes, 3);
        QCOMPARE(h->hoursLeft().value(), 27184);
        QVERIFY(h->problems().isEmpty());
    }
    void missingValues() {
        QVERIFY(!readSsdHealth({}, properties()));
        QVariantMap a = attributes();
        a.remove("avail_spare");
        a["wctemp"] = 0;
        const auto h = readSsdHealth(a, {});
        QVERIFY(h && !h->spare && !h->temp && !h->warnTemp && !h->hoursLeft());
        QVERIFY(h->problems().isEmpty());
    }
    void pace() {
        SsdHealth h;
        h.hours = 100;
        for (const int used : {0, 2, 100, 140}) {
            h.used = used;
            QVERIFY(!h.hoursLeft());
        }
        QCOMPARE(h.percent(), 0);
        QVERIFY(h.problems().first().text.contains("ömrü"));
    }
    void problems() {
        const auto with = [](const char *key, const QVariant &v, const QStringList &warnings = {}) {
            QVariantMap a = attributes(), p = properties();
            a[key] = v;
            p["SmartCriticalWarning"] = warnings;
            QStringList out;
            for (const SsdProblem &problem : readSsdHealth(a, p)->problems())
                out += problem.text;
            return out;
        };
        QVERIFY(with("avail_spare", 4).value(0).contains("yedek alanı"));
        QVERIFY(with("avail_spare", 5).isEmpty());
        QVERIFY(with("media_errors", 3ull).value(0).contains("3 veri hatası"));
        QVERIFY(with("x", 0, {"temperature"}).value(0).contains("ısındı"));
        const QStringList all = with("media_errors", 3ull, {"temperature", "readonly"});
        QCOMPARE(all.size(), 3);
        QVERIFY(all[0].contains("salt okunur")); // the worst one
    }
};
QTEST_GUILESS_MAIN(TestSsd)
#include "test_ssd.moc"
