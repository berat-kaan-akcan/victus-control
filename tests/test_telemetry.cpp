#include "fixture.h"
#include "telemetry.h"

class TestTelemetry : public QObject {
    Q_OBJECT
private slots:
    void memoryModulesInSlotOrder() {
        FakeRoot r;
        QVERIFY(Telemetry(r.path()).ramTemps().isEmpty());
        const QString h = "sys/class/hwmon/hwmon";
        for (const auto &[number, slot, temp] : {std::tuple{"5", "15-0052", "42750"}, {"6", "15-0050", "61250"}, {"7", "15-0051", ""}}) {
            r.write(h + number + "/name", "spd5118\n");
            r.write(h + number + "/temp1_input", temp);
            r.write(QString("sys/devices/i2c-15/") + slot + "/name", "spd5118\n");
            QVERIFY(QFile::link(QString("../../../devices/i2c-15/") + slot, r.path() + '/' + h + number + "/device"));
        }
        r.write(h + "1/name", "nvme\n");
        r.write(h + "1/temp1_input", "40000\n");
        QCOMPARE(Telemetry(r.path()).ramTemps(), QList<double>({61.25, 42.75}));
    }
    void findsSensorsByNameNotNumber() {
        FakeRoot r;
        r.write("sys/class/hwmon/hwmon9/name", "hp\n");
        r.write("sys/class/hwmon/hwmon9/fan1_input", "2200\n");
        r.write("sys/class/hwmon/hwmon9/fan2_input", "2500\n");
        r.write("sys/class/hwmon/hwmon3/name", "coretemp\n");
        r.write("sys/class/hwmon/hwmon3/temp2_input", "47000\n");
        r.write("sys/class/hwmon/hwmon3/temp2_label", "Core 0\n");
        r.write("sys/class/hwmon/hwmon3/temp1_input", "52000\n");
        r.write("sys/class/hwmon/hwmon3/temp1_label", "Package id 0\n");
        r.write("sys/class/hwmon/hwmon1/name", "nvme\n");
        r.write("sys/class/hwmon/hwmon1/temp1_input", "42850\n");
        const Snapshot s = Telemetry(r.path()).read();
        QCOMPARE(s.fan1Rpm, std::optional(2200));
        QCOMPARE(s.fan2Rpm, std::optional(2500));
        QCOMPARE(s.cpuTemp, std::optional(52.0));
        QCOMPARE(s.nvmeTemp, std::optional(42.85));
    }
    void missingSensorsAreEmpty() {
        FakeRoot r;
        const Snapshot s = Telemetry(r.path()).read();
        QVERIFY(!s.cpuTemp && !s.cpuWatts && !s.fan1Rpm && !s.fan2Rpm);
        QVERIFY(!s.batteryPercent && !s.batteryHealth && !s.muxMode);
        QVERIFY(!s.gpuAsleep);
        QVERIFY(s.boardName.isEmpty());
    }
    void unreadableNumberIsEmpty() {
        FakeRoot r;
        r.write("sys/class/hwmon/hwmon0/name", "hp\n");
        r.write("sys/class/hwmon/hwmon0/fan1_input", "garbage\n");
        QVERIFY(!Telemetry(r.path()).read().fan1Rpm);
    }
    void batteryHealth() {
        FakeRoot r;
        r.write("sys/class/power_supply/ACAD/type", "Mains\n");
        r.write("sys/class/power_supply/BAT1/type", "Battery\n");
        r.write("sys/class/power_supply/BAT1/capacity", "100\n");
        r.write("sys/class/power_supply/BAT1/status", "Full\n");
        r.write("sys/class/power_supply/BAT1/energy_full", "52940000\n");
        r.write("sys/class/power_supply/BAT1/energy_now", "49070000\n");
        r.write("sys/class/power_supply/BAT1/power_now", "12400000\n");
        r.write("sys/class/power_supply/BAT1/energy_full_design", "70070000\n");
        const Snapshot s = Telemetry(r.path()).read();
        QCOMPARE(s.batteryPercent, std::optional(100));
        QCOMPARE(s.batteryStatus, QStringLiteral("Full"));
        QCOMPARE(s.batteryName, QStringLiteral("BAT1"));
        QCOMPARE(s.batteryWatts, std::optional(12.4));
        QCOMPARE(s.batteryWh, std::optional(49.07));
        QVERIFY(s.batteryHealth && qAbs(*s.batteryHealth - 75.6) < 0.1);
    }
    void pluggedFromAnySupply() {
        FakeRoot r;
        QVERIFY(!Telemetry(r.path()).read().plugged);
        r.write("sys/class/power_supply/ACAD/type", "Mains\n");
        r.write("sys/class/power_supply/ACAD/online", "0\n");
        QCOMPARE(Telemetry(r.path()).read().plugged, std::optional(false));
        r.write("sys/class/power_supply/ucsi/type", "USB\n");
        r.write("sys/class/power_supply/ucsi/online", "1\n");
        QCOMPARE(Telemetry(r.path()).read().plugged, std::optional(true));
    }
    void suspendedGpuIsReported() {
        FakeRoot r;
        const QString dev = "sys/bus/pci/devices/0000:01:00.0/";
        r.write(dev + "vendor", "0x10de\n");
        r.write(dev + "class", "0x030000\n");
        r.write(dev + "power/runtime_status", "suspended\n");
        QVERIFY(Telemetry(r.path()).read().gpuAsleep);
        r.write(dev + "power/runtime_status", "active\n");
        QVERIFY(!Telemetry(r.path()).read().gpuAsleep);
    }
    void parsesSmi() {
        const GpuReading g = parseNvidiaSmi("44, 20.10, 6, 315, 38, 6141\n");
        QCOMPARE(g.temp, std::optional(44.0));
        QCOMPARE(g.watts, std::optional(20.10));
        QCOMPARE(g.util, std::optional(6));
        QCOMPARE(g.mhz, std::optional(315));
        QCOMPARE(g.memUsed, std::optional<qint64>(38));
        QCOMPARE(g.memTotal, std::optional<qint64>(6141));
    }
    void rejectsBogusSmi() {
        const GpuReading g = parseNvidiaSmi("437, 590.01, 0, 2355, 38, 6141\n");
        QVERIFY(!g.watts);
        QVERIFY(!g.temp);
        QCOMPARE(g.mhz, std::optional(2355));
        QVERIFY(!parseNvidiaSmi("[N/A], [N/A], 0, 1, 2, 3").watts);
        QVERIFY(!parseNvidiaSmi("NVIDIA-SMI has failed").temp);
    }
    void idleGpuIsPolledRarely() {
        // Polling keeps the GPU awake, so an idle one must be left alone long enough to suspend.
        QCOMPARE(gpuPollIntervalMs(parseNvidiaSmi("44, 3.1, 0, 315, 38, 6141")), 30000);
        QCOMPARE(gpuPollIntervalMs(parseNvidiaSmi("70, 80, 95, 2400, 4000, 6141")), 2000);
        QCOMPARE(gpuPollIntervalMs(GpuReading()), 30000);
    }
    void cpuUsageFromStat() {
        FakeRoot r;
        r.write("proc/stat", "cpu  100 0 100 700 100 0 0 0 0 0\ncpu0 1 1 1 1\n");
        Telemetry t(r.path());
        QVERIFY(!t.read().cpuUsage); // needs two samples
        r.write("proc/stat", "cpu  150 0 125 750 175 0 0 0 0 0\n");
        const auto u = t.read().cpuUsage;
        QVERIFY(u && qAbs(*u - 37.5) < 0.01);
    }
    void energyWrapsAround() {
        QCOMPARE(wattsFromEnergy(1'000'000, 41'000'000, 262'143'328'850, 2.0), std::optional(20.0));
        QCOMPARE(wattsFromEnergy(90'000'000, 10'000'000, 100'000'000, 2.0), std::optional(10.0));
        QVERIFY(!wattsFromEnergy(1, 2, 100, 0.0));
    }
};
QTEST_GUILESS_MAIN(TestTelemetry)
#include "test_telemetry.moc"
