#include "badge.h"
#include "fixture.h"
#include "tray.h"

#include <QAction>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QPainter>
#include <QPixmapCache>
#include <QProcess>

// Runs on a private bus with the real service on fake hardware.
class TestTray : public QObject {
    Q_OBJECT
    FakeRoot m_root;
    QProcess m_daemon;
    QByteArray fanFile() {
        QFile f(m_root.path() + "/sys/class/hwmon/hwmon4/pwm1_enable");
        return f.open(QIODevice::ReadOnly) ? f.readAll().trimmed() : QByteArray();
    }
private slots:
    void initTestCase() {
        qputenv("DBUS_SYSTEM_BUS_ADDRESS", qgetenv("DBUS_SESSION_BUS_ADDRESS"));
        qputenv("XDG_CONFIG_HOME", (m_root.path() + "/config").toUtf8());
        m_root.write("sys/class/dmi/id/board_name", "8BBE\n");
        m_root.write("sys/class/hwmon/hwmon4/name", "hp\n");
        for (const char *f : {"pwm1_enable", "pwm1", "pwm2"})
            m_root.write(QString("sys/class/hwmon/hwmon4/") + f, "2\n");
        m_root.write("sys/class/hwmon/hwmon4/fan1_input", "2200\n");
        m_root.write("sys/class/hwmon/hwmon4/fan2_input", "2300\n");
        m_root.write("sys/class/hwmon/hwmon7/name", "coretemp\n");
        m_root.write("sys/class/hwmon/hwmon7/temp1_label", "Package id 0\n");
        m_root.write("sys/class/hwmon/hwmon7/temp1_input", "52400\n");
        m_root.write("sys/firmware/acpi/platform_profile", "performance\n");
        m_daemon.start(qEnvironmentVariable("VICTUSD"), {"--session", "--root", m_root.path(), "--state", m_root.path() + "/s.json"});
        QTRY_VERIFY(QDBusConnection::sessionBus().interface()->isServiceRegistered("org.victuskontrol.Daemon"));
    }
    void cleanupTestCase() {
        m_daemon.terminate();
        m_daemon.waitForFinished();
    }
    void showsAndSwitches() {
        Tray t(m_root.path());
        QAction *automatic = t.menu().findChild<QAction *>("fan:auto"), *max = t.menu().findChild<QAction *>("fan:max");
        QVERIFY(automatic && max);
        QTRY_VERIFY(automatic->isChecked() && max->isEnabled());
        QVERIFY(t.menu().findChild<QAction *>("power:performance")->isChecked());
        QCOMPARE(t.toolTip(), "İşlemci 52 °C\nFanlar 2200 / 2300 devir\nPerformans modu, fanlar otomatik");
        max->trigger();
        QTRY_COMPARE(fanFile(), "0");
        QTRY_VERIFY(t.toolTip().endsWith("fanlar tam hızda"));
    }
    void staysSmall() {
        // The panel asks for the picture after every change; those must not pile up.
        Tray t(m_root.path());
        QPixmapCache::clear();
        int kept = 0;
        for (int i = 0; i < 40; ++i) {
            QPixmap big(64, 64);
            big.fill(Qt::red);
            QPixmapCache::insert(QString::number(i), big);
        }
        for (int i = 0; i < 40; ++i)
            kept += QPixmapCache::find(QString::number(i), nullptr);
        QVERIFY2(kept < 10, qPrintable(QString::number(kept)));
    }
    void tellsTheRemainingTime() {
        const QString battery = "sys/class/power_supply/BAT1/";
        for (const auto &[name, text] : {std::pair("type", "Battery"), {"capacity", "60"}, {"status", "Discharging"}, {"power_now", "10000000"},
                                         {"energy_now", "30000000"}, {"energy_full", "50000000"}, {"energy_full_design", "70000000"}})
            m_root.write(battery + name, text);
        Tray t(m_root.path());
        QVERIFY2(t.toolTip().contains("\nPil %60, yaklaşık 3 sa kaldı\n"), qPrintable(t.toolTip()));
        m_root.write(battery + "status", "Charging");
        t.refresh();
        QVERIFY2(t.toolTip().contains("\nPil %60\n"), qPrintable(t.toolTip())); // the reading has to settle first
        Tray later(m_root.path());
        QVERIFY2(later.toolTip().contains("\nPil %60, yaklaşık 1 sa sonra %80\n"), qPrintable(later.toolTip()));
        m_root.write(battery + "status", "Not charging");
        t.refresh();
        QVERIFY2(t.toolTip().contains("\nPil %60\n"), qPrintable(t.toolTip()));
    }
    void switchesProfiles() {
        // "Ders" without the power mode, which this bus has no service for.
        m_root.write("config/victus-kontrol/settings.json",
                     "{\"keyboardColor\":\"#00ff00\",\"profiles\":[{\"name\":\"A&B\",\"fan\":\"max\",\"watts\":35},{\"name\":\"Gece\",\"fan\":\"auto\",\"light\":\"off\"}]}");
        Tray t(m_root.path());
        const auto item = [&](const char *name) { return t.menu().findChild<QAction *>(name); };
        QVERIFY(item("profile:0") && item("profile:1") && !item("profile:2"));
        QCOMPARE(t.menu().actions().at(1), item("profile:0"));
        QCOMPARE(item("profile:0")->text(), "A&&B");
        item("profile:0")->trigger();
        QTRY_COMPARE(fanFile(), "0");
        item("profile:1")->trigger();
        QTRY_COMPARE(fanFile(), "2");
        QTRY_VERIFY(item("profile:1")->isChecked() && !item("profile:0")->isChecked());
        QFile f(m_root.path() + "/config/victus-kontrol/settings.json");
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray stored = f.readAll();
        QVERIFY(stored.contains("\"keyboardOn\": false") && stored.contains("#00ff00") && stored.contains("\"cpuWatts\": 35"));
        t.menu().findChild<QAction *>("fan:max")->trigger(); // by hand: no profile matches any more
        QTRY_COMPARE(fanFile(), "0");
        QTRY_VERIFY(!item("profile:1")->isChecked());
        // The app removed one.
        m_root.write("config/victus-kontrol/settings.json", "{\"profiles\":[{\"name\":\"Tek\"}]}");
        QFile::rename(m_root.path() + "/config/victus-kontrol/settings.json", m_root.path() + "/config/victus-kontrol/x");
        QFile::rename(m_root.path() + "/config/victus-kontrol/x", m_root.path() + "/config/victus-kontrol/settings.json");
        QTRY_VERIFY(item("profile:0") && item("profile:0")->text() == "Tek" && !item("profile:1"));
    }
    void badgesLookRight() {
        const auto plate = [](std::optional<int> temp, const char *profile) {
            return badge(temp, profile, 44).toImage().pixelColor(22, 4).name();
        };
        QCOMPARE(plate(52, "low-power"), "#5ed3b3");
        QCOMPARE(plate(52, "balanced"), "#6ea8ff");
        QCOMPARE(plate(52, "performance"), "#ff8466");
        QCOMPARE(plate(95, "performance"), "#ffc857");
        QVERIFY(badge(52, "", 44).toImage() != badge(53, "", 44).toImage());
        QVERIFY(!badge({}, "", 22).isNull());
        if (const QString out = qEnvironmentVariable("BADGES"); !out.isEmpty()) {
            QImage sheet(640, 90, QImage::Format_RGB32);
            QPainter p(&sheet);
            p.fillRect(0, 0, 320, 90, QColor("#eff0f1"));
            p.fillRect(320, 0, 320, 90, QColor("#1b1e20"));
            for (int half : {0, 320}) {
                int x = half + 8;
                for (const auto &[temp, profile] : QList<std::pair<int, QString>>{{48, "low-power"}, {61, "balanced"}, {77, "performance"}, {97, "performance"}, {100, "balanced"}}) {
                    p.drawPixmap(x, 8, badge(temp, profile, 22));
                    p.drawPixmap(x, 38, badge(temp, profile, 44));
                    x += 56;
                }
            }
            p.end();
            sheet.save(out);
        }
    }
};
QTEST_MAIN(TestTray)
#include "test_tray.moc"
