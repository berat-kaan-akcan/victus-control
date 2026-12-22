#include "fixture.h"
#include "memory.h"

static const QString kApps = "sys/fs/cgroup/user.slice/user-1000.slice/user@1000.service/app.slice/";

class TestMemory : public QObject {
    Q_OBJECT
private slots:
    void parsesMemInfo() {
        FakeRoot r;
        r.write("proc/meminfo", "MemTotal:       16048576 kB\nMemFree: 2048000 kB\nBuffers: 1024 kB\nCached: 3072000 kB\nShmem: 1024000 kB\nSReclaimable: 102400 kB\nMemAvailable:    3774874 kB\n"
                                "SwapTotal:      24432640 kB\nSwapFree:       14785536 kB\n");
        const auto m = readMemInfo(r.path());
        QVERIFY(m);
        QCOMPARE(m->totalMb, 15672);
        QCOMPARE(m->availableMb, 3686);
        QCOMPARE(m->swapUsedMb, 9421);
        QCOMPARE(m->freeMb, 2000);
        QCOMPARE(m->cacheMb, 2101); // without shared memory
    }
    void missingMemInfo() {
        FakeRoot r;
        QVERIFY(!readMemInfo(r.path()));
    }
    void unitNames() {
        QCOMPARE(appNameFromUnit("app-antigravity\\x2dide@5d3374e7d73347b0.service"), "antigravity-ide");
        QCOMPARE(appNameFromUnit("app-org.kde.dolphin-2814.scope"), "org.kde.dolphin");
        QCOMPARE(appNameFromUnit("app-flatpak-org.mozilla.firefox-991.scope"), "org.mozilla.firefox");
        QCOMPARE(appNameFromUnit("nashi-inputd.service"), "nashi-inputd");
        QCOMPARE(appNameFromUnit("dbus-:1.2-org.flameshot.Flameshot@0.service"), "org.flameshot.Flameshot");
        QCOMPARE(appNameFromUnit("app-org.kde.kate@autostart.service"), "org.kde.kate");
        QCOMPARE(appNameFromUnit("app-io.example.Tool-autostart.scope"), "io.example.Tool");
        QCOMPARE(appNameFromUnit("app-io.example.Tool\\x2dautostart@autostart.service"), "io.example.Tool");
    }
    void mergesSameApp() {
        FakeRoot r;
        r.write(kApps + "app-chrome-1.scope/memory.current", "104857600\n");
        r.write(kApps + "app-chrome-1.scope/memory.swap.current", "52428800\n");
        r.write(kApps + "app-chrome-2.scope/memory.current", "104857600\n");
        const auto apps = readApps(r.path(), 1000);
        QCOMPARE(apps.size(), 1);
        QCOMPARE(apps[0].name, "chrome");
        QCOMPARE(apps[0].ramMb, 200);
        QCOMPARE(apps[0].swapMb, 50);
    }
    void usesDesktopNamesAndMergesByThem() {
        FakeRoot r;
        r.write("usr/share/applications/com.google.Chrome.desktop",
                "[Desktop Entry]\nName=Google Chrome\nName[de]=Chrom\n[Desktop Action new]\nName=New Window\n");
        r.write("usr/share/applications/google-chrome.desktop", "[Desktop Entry]\nName=Google Chrome\n");
        r.write(kApps + "app-com.google.Chrome-1.scope/memory.current", "104857600\n");
        r.write(kApps + "app-google\\x2dchrome@ab.service/memory.current", "104857600\n");
        r.write(kApps + "app-unknown-3.scope/memory.current", "1048576\n");
        const auto apps = readApps(r.path(), 1000);
        QCOMPARE(apps.size(), 2);
        QCOMPARE(apps[0].name, "Google Chrome");
        QCOMPARE(apps[0].ramMb, 200);
        QCOMPARE(apps[1].name, "unknown");
    }
    void skipsVanishedUnits() {
        FakeRoot r;
        QDir().mkpath(r.path() + "/" + kApps + "app-gone-1.scope");
        r.write(kApps + "app-kate-2.scope/memory.current", "10485760\n");
        const auto apps = readApps(r.path(), 1000);
        QCOMPARE(apps.size(), 1);
        QCOMPARE(apps[0].name, "kate");
    }
    void sortsByTotal() {
        FakeRoot r;
        r.write(kApps + "app-small-1.scope/memory.current", "209715200\n");
        r.write(kApps + "app-swapped-2.scope/memory.current", "10485760\n");
        r.write(kApps + "app-swapped-2.scope/memory.swap.current", "524288000\n");
        const auto apps = readApps(r.path(), 1000);
        QCOMPARE(apps.size(), 2);
        QCOMPARE(apps[0].name, "swapped");
    }
    void findsNestedSlices() {
        FakeRoot r;
        r.write(kApps + "app-konsole.slice/app-konsole-7.scope/memory.current", "10485760\n");
        const auto apps = readApps(r.path(), 1000);
        QCOMPARE(apps.size(), 1);
        QCOMPARE(apps[0].name, "konsole");
    }
};
QTEST_GUILESS_MAIN(TestMemory)
#include "test_memory.moc"
