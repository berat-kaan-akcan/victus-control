#include "fixture.h"
#include "gpuwatch.h"

#include <QJsonArray>
#include <unistd.h>

class TestGpuWatch : public QObject {
    Q_OBJECT
    static constexpr const char *kCard = "sys/bus/pci/devices/0000:01:00.0/";
    static void card(FakeRoot &r) {
        r.write(QString(kCard) + "vendor", "0x10de\n");
        r.write(QString(kCard) + "class", "0x030000\n");
        r.write(QString(kCard) + "drm/card0/dev", "");
        r.write(QString(kCard) + "drm/renderD129/dev", "");
        r.write(QString(kCard) + "power/runtime_active_time", "3480798\n");
        r.write(QString(kCard) + "power/runtime_suspended_time", "82621793\n");
        r.write("sys/bus/pci/devices/0000:00:02.0/vendor", "0x8086\n");
        r.write("sys/bus/pci/devices/0000:00:02.0/class", "0x030000\n");
        status(r, "suspended");
    }
    static void status(FakeRoot &r, const char *s) { r.write(QString(kCard) + "power/runtime_status", s); }
    static void process(FakeRoot &r, int pid, const char *comm, const char *unit, const char *open = nullptr) {
        const QString dir = QString("proc/%1/").arg(pid);
        r.write(dir + "comm", QByteArray(comm) + "\n");
        r.write(dir + "cgroup", QByteArray("0::/user.slice/user-1000.slice/user@1000.service/app.slice/") + unit + "\n");
        QDir().mkpath(r.path() + "/" + dir + "fd");
        QFile::link("/dev/null", r.path() + "/" + dir + "fd/0");
        if (open)
            QFile::link(open, r.path() + "/" + dir + "fd/7");
    }
private slots:
    void findsTheCard() {
        FakeRoot r;
        QVERIFY(!GpuWatch(r.path()).present());
        QCOMPARE(GpuWatch(r.path()).report(5, 1000)["present"].toBool(), false);
        card(r);
        QCOMPARE(GpuWatch(r.path()).nodes(), (QStringList{"/dev/nvidia0", "/dev/nvidiactl", "/dev/dri/card0", "/dev/dri/renderD129"}));
    }
    void namesTheOneWhoOpenedIt() {
        FakeRoot r;
        card(r);
        process(r, 10, "chrome", "app-com.google.Chrome-10.scope");
        process(r, 11, "blender", "app-org.kde.konsole-3.scope/tab(3).scope");
        GpuWatch w(r.path());
        w.tick(100);
        w.opened(10, 110);
        w.tick(120); // still asleep: that one did not wake it
        w.opened(11, 130);
        status(r, "resuming");
        w.opened(10, 131); // came later
        status(r, "active");
        w.tick(132);
        QJsonObject o = w.report(141, 1000);
        QCOMPARE(o["asleep"].toBool(), false);
        QCOMPARE(o["since"].toInt(), 131);
        QCOMPARE(o["awakeSeconds"].toInt(), 3480);
        QCOMPARE(o["wakers"].toArray().size(), 1);
        QJsonObject first = o["wakers"][0].toObject();
        QCOMPARE(first["program"].toString(), "blender");
        QCOMPARE(first["unit"].toString(), "app-org.kde.konsole-3.scope");
        QCOMPARE(first["seconds"].toInt(), 10);
        status(r, "suspended");
        w.tick(151);
        w.tick(500);
        w.opened(11, 510);
        status(r, "active");
        w.tick(512);
        first = w.report(513, 1000)["wakers"][0].toObject();
        QCOMPARE(first["count"].toInt(), 2);
        QCOMPARE(first["seconds"].toInt(), 21);
        QCOMPARE(first["last"].toInt(), 512);
    }
    void admitsWhenItDoesNotKnow() {
        FakeRoot r;
        card(r);
        process(r, 10, "chrome", "app-com.google.Chrome-10.scope");
        GpuWatch w(r.path());
        w.tick(100);
        w.opened(10, 110);
        status(r, "active");
        w.tick(130); // too long after chrome
        QCOMPARE(w.report(131, 1000)["wakers"][0]["program"].toString(), "");
        QCOMPARE(w.report(131, 1000)["wakers"][0]["count"].toInt(), 1);
    }
    void excusesTheStartAndTheComputersOwnSleep() {
        FakeRoot r;
        card(r);
        status(r, "active");
        GpuWatch w(r.path());
        w.tick(100);
        QVERIFY(w.report(101, 1000)["wakers"].toArray().isEmpty());
        status(r, "suspended");
        w.tick(110);
        w.computerWoke();
        status(r, "active");
        w.tick(120);
        status(r, "suspended");
        w.tick(130);
        QVERIFY(w.report(131, 1000)["wakers"].toArray().isEmpty());
        status(r, "active");
        w.tick(140);
        QCOMPARE(w.report(141, 1000)["wakers"].toArray().size(), 1);
    }
    void listsWhoHasItOpen() {
        FakeRoot r;
        card(r);
        process(r, 10, "chrome", "app-com.google.Chrome-10.scope", "/dev/nvidia0");
        process(r, 12, "chrome", "app-com.google.Chrome-10.scope", "/dev/dri/renderD129");
        process(r, 13, "plasmashell", "plasma-plasmashell.service", "/dev/dri/renderD128"); // the other card
        process(r, 14, "nvidia-smi", "victusd.service", "/dev/nvidiactl"); // ourselves
        QCOMPARE(GpuWatch(r.path()).holders(), (QList<GpuUser>{{"app-com.google.Chrome-10.scope", "chrome"}}));
    }
    void hidesOtherPeoplesPrograms() {
        FakeRoot r;
        card(r);
        process(r, 10, "chrome", "app-com.google.Chrome-10.scope", "/dev/nvidia0");
        r.write("proc/10/status", "Name:\tchrome\nUid:\t1001\t1001\t1001\t1001\n");
        process(r, 11, "nvidia-powerd", "x.service", "/dev/nvidia0");
        r.write("proc/11/status", "Uid:\t0\t0\t0\t0\n");
        GpuWatch w(r.path());
        w.tick(100);
        w.opened(10, 110);
        status(r, "active");
        w.tick(111);
        QCOMPARE(w.report(112, 1000)["wakers"][0]["program"].toString(), "other");
        QCOMPARE(w.report(112, 1000)["holders"].toArray().size(), 1);
        for (uint viewer : {0u, 1001u}) {
            QCOMPARE(w.report(112, viewer)["wakers"][0]["program"].toString(), "chrome");
            QCOMPARE(w.report(112, viewer)["holders"].toArray().size(), 2);
        }
    }
    void hearsAFileBeingOpened() {
        FakeRoot r;
        r.write("a", "x");
        OpenWatcher w;
        QSignalSpy spy(&w, &OpenWatcher::opened);
        QVERIFY(!w.watch({r.path() + "/missing"}));
        QVERIFY(!w.active());
        if (!w.watch({r.path() + "/missing", r.path() + "/a"}))
            QSKIP("this file system or kernel cannot report who opens a file");
        QFile f(r.path() + "/a");
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(spy.wait(1000));
        QCOMPARE(spy.first().first().toLongLong(), qint64(getpid()));
    }
};
QTEST_GUILESS_MAIN(TestGpuWatch)
#include "test_gpuwatch.moc"
