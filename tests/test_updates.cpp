#include "fixture.h"
#include "updates.h"

class TestUpdates : public QObject {
    Q_OBJECT
private slots:
    void parsesAndSortsDriversFirst() {
        const auto u = parseUpdates("zlib 1:1.3-1 -> 1:1.4-1\nmesa 3:26.3.3-1 -> 3:26.3.4-1\nabc 1-1 -> 2-1\n", "tool-bin 1-1 -> 2-1\n");
        QCOMPARE(u.size(), 4);
        QCOMPARE(u[0], (PackageUpdate{"mesa", "3:26.3.3-1", "3:26.3.4-1", true, false}));
        QCOMPARE(u[1].name, "abc");
        QCOMPARE(u[2].name, "zlib");
        QCOMPARE(u[3], (PackageUpdate{"tool-bin", "1-1", "2-1", false, true}));
    }
    void ignoresAnythingElse() {
        QVERIFY(parseUpdates("").isEmpty());
        QVERIFY(parseUpdates(":: Synchronizing\n==> ERROR: x\nfoo 1-1\n--sysroot=/ 1 -> 2\na;b 1 -> 2\na,b 1 -> 2\n").isEmpty());
    }
    void knowsDrivers() {
        for (const char *n : {"linux", "linux-cachyos-deckify", "linux-cachyos-deckify-nvidia-open", "linux-headers", "linux-firmware-intel",
                              "nvidia-utils", "lib32-nvidia-utils", "mesa", "lib32-mesa", "intel-ucode", "vulkan-intel", "victus-kontrol-dkms"})
            QVERIFY2(isDriverPackage(n), n);
        for (const char *n : {"linux-api-headers", "util-linux", "mesa-utils", "firefox", "nvtop"})
            QVERIFY2(!isDriverPackage(n), n);
    }
    void firmware() {
        QVERIFY(parseFirmwareUpdates("{\"Devices\": []}").isEmpty());
        QVERIFY(parseFirmwareUpdates("junk").isEmpty());
        const auto f = parseFirmwareUpdates(R"({"Devices":[{"Name":"SSD","Version":"1","Releases":[{"Version":"3"},{"Version":"2"}]},{"Name":"x"}]})");
        QCOMPARE(f, (QList<FirmwareUpdate>{{"SSD", "1", "3"}}));
    }
    void versions() {
        QCOMPARE(plainVersion("3:26.3.3-1"), "26.3.3");
        QCOMPARE(plainVersion("620.85.02-2"), "620.85.02");
        QCOMPARE(plainVersion("20261110-1.1"), "20261110");
    }
    void restart() {
        FakeRoot r;
        QCOMPARE(restartReason(r.path(), "7.3.9", ""), "kernel");
        r.write("usr/lib/modules/7.3.9/pkgbase", "linux\n");
        QCOMPARE(restartReason(r.path(), "7.3.9", "620.85.02-2"), ""); // no NVIDIA module loaded
        r.write("sys/module/nvidia/version", "620.85.02\n");
        QCOMPARE(restartReason(r.path(), "7.3.9", "620.85.02-2"), "");
        QCOMPARE(restartReason(r.path(), "7.3.9", "1:620.91.01-1"), "nvidia");
    }
    void modulesPerKernel() {
        FakeRoot r;
        r.write("usr/lib/modules/7.3.9/pkgbase", "linux\n");
        r.write("usr/lib/modules/7.3.9/updates/dkms/victus-battery.ko.zst", "");
        QCOMPARE(kernelsWithoutModules(r.path()), QStringList{"7.3.9"});
        r.write("usr/lib/modules/7.3.9/updates/dkms/hp-omen-extra.ko.zst", "");
        r.write("usr/lib/modules/7.2.0/build/x", ""); // a removed kernel
        QVERIFY(kernelsWithoutModules(r.path()).isEmpty());
    }
    void commands() {
        QCOMPARE(updateCommand({}, true), QStringList{"arch-update"});
        QCOMPARE(updateCommand({}, false), (QStringList{"sudo", "pacman", "-Syu"}));
        QCOMPARE(updateCommand({"mesa", "linux"}, true), (QStringList{"sudo", "pacman", "-Syu", "--ignore", "mesa,linux"}));
    }
};
QTEST_GUILESS_MAIN(TestUpdates)
#include "test_updates.moc"
