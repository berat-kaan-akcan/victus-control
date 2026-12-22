#include "fixture.h"
#include "intelapps.h"

class TestIntelApps : public QObject {
    Q_OBJECT
    static QByteArray read(const FakeRoot &r, const char *path) {
        QFile f(r.path() + "/" + path);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }
    static IntelApps apps(const FakeRoot &r) {
        return IntelApps({{r.path() + "/own", r.path() + "/desk"}, {r.path() + "/sys"}, r.path() + "/mesa.json", r.path() + "/icd"});
    }
    static QByteArray entry(const QByteArray &name, const QByteArray &exec, const QByteArray &more = {}) {
        return "#!/usr/bin/env xdg-open\n[Desktop Entry]\nType=Application\nName=" + name + "\nExec=" + exec + "\n" + more;
    }
    static void drivers(FakeRoot &r) {
        r.write("mesa.json", "{}");
        r.write("icd/intel_icd.json", "{}");
        r.write("icd/nvidia_icd.json", "{}");
        QDir().mkpath(r.path() + "/own");
    }
private slots:
    void copiesASystemEntryAndRemovesTheCopy() {
        FakeRoot r;
        drivers(r);
        const QByteArray original = entry("Tarayıcı", "cat %U", "\n[Desktop Action new]\nName=Yeni\nExec=cat --new\n");
        r.write("sys/browser.desktop", original);
        QVERIFY(apps(r).offered("browser"));
        QVERIFY(apps(r).chosen().isEmpty());
        QCOMPARE(apps(r).choose("browser", true), QString());
        const QByteArray ours = read(r, "own/browser.desktop"), start = "Exec=env VICTUS_KONTROL=intel __EGL_VENDOR_LIBRARY_FILENAMES="
            + r.path().toUtf8() + "/mesa.json __GLX_VENDOR_LIBRARY_NAME=mesa VK_DRIVER_FILES=" + r.path().toUtf8() + "/icd/intel_icd.json cat ";
        QVERIFY2(ours.contains(start + "%U\n") && ours.contains(start + "--new\n"), ours);
        QCOMPARE(read(r, "sys/browser.desktop"), original);
        QCOMPARE(apps(r).chosen(), (QList<IntelApp>{{"browser", "Tarayıcı"}}));
        QCOMPARE(apps(r).choose("browser", true), QString()); // twice changes nothing
        QCOMPARE(read(r, "own/browser.desktop"), ours);
        QCOMPARE(apps(r).choose("browser", false), QString());
        QVERIFY(!QFile::exists(r.path() + "/own/browser.desktop"));
        QVERIFY(apps(r).chosen().isEmpty());
    }
    void restoresTheUsersOwnEntryExactly() {
        FakeRoot r;
        drivers(r);
        const QByteArray mine = entry("Benim", "env A=1 cat \"b c\" %F", "DBusActivatable=true\nX-Foo=\xff\n\n");
        r.write("own/mine.desktop", mine);
        QFile::setPermissions(r.path() + "/own/mine.desktop", QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        r.write("sys/mine.desktop", entry("Sistem", "tac"));
        QCOMPARE(apps(r).choose("mine", true), QString());
        const QByteArray ours = read(r, "own/mine.desktop");
        QVERIFY(ours.contains("DBusActivatable=false\n") && ours.contains(" env A=1 cat \"b c\" %F\n") && !ours.contains("Copy="));
        QVERIFY(QFile::permissions(r.path() + "/own/mine.desktop") & QFile::ExeOwner);
        QCOMPARE(apps(r).choose("mine", false), QString());
        QCOMPARE(read(r, "own/mine.desktop"), mine);
    }
    void coversEveryEntryOfTheSameProgram() {
        FakeRoot r;
        drivers(r);
        r.write("sys/com.browser.desktop", entry("B", "cat %U"));
        r.write("sys/browser.desktop", entry("B", QStandardPaths::findExecutable("cat").toUtf8() + " --x"));
        r.write("own/webapp.desktop", entry("W", "cat --app=1"));
        r.write("desk/icon.desktop", entry("I", "cat"));
        r.write("sys/other.desktop", entry("O", "cat other %U"));
        r.write("sys/shell1.desktop", entry("S", "sh -c one"));
        r.write("sys/shell2.desktop", entry("S", "sh -c two"));
        // A start script leads to the same program, as with Chrome and its web applications.
        r.write("start", "#!/bin/bash\n# exec /bin/false\nexec " + QFileInfo(QStandardPaths::findExecutable("cat")).canonicalFilePath().toUtf8() + " $FLAGS \"$@\"\n");
        QFile::setPermissions(r.path() + "/start", QFile::ReadOwner | QFile::ExeOwner);
        r.write("sys/script.desktop", entry("B", r.path().toUtf8() + "/start %U"));
        QCOMPARE(apps(r).choose("com.browser", true), QString());
        for (const char *f : {"own/script.desktop", "own/com.browser.desktop", "own/browser.desktop", "own/webapp.desktop", "desk/icon.desktop"})
            QVERIFY2(read(r, f).contains("X-VictusKontrol-Intel=com.browser\n"), f);
        QVERIFY(!QFile::exists(r.path() + "/own/other.desktop"));
        QCOMPARE(apps(r).chosen().size(), 1);
        QCOMPARE(apps(r).choose("shell1", true), QString());
        QVERIFY(!QFile::exists(r.path() + "/own/shell2.desktop"));
        QCOMPARE(apps(r).choose("com.browser", false), QString());
        QCOMPARE(QDir(r.path() + "/own").entryList(QDir::Files), (QStringList{"shell1.desktop", "webapp.desktop"}));
        QCOMPARE(read(r, "desk/icon.desktop"), entry("I", "cat"));
    }
    void followsUpdatesButKeepsEdits() {
        FakeRoot r;
        drivers(r);
        for (const char *id : {"a", "b", "c"})
            r.write(QString("sys/%1.desktop").arg(id), entry(id, QByteArray("prog-") + id));
        for (const char *id : {"a", "b", "c"})
            QCOMPARE(apps(r).choose(id, true), QString());
        r.write("sys/a.desktop", entry("a", "prog-a --updated"));
        QFile::remove(r.path() + "/sys/b.desktop");
        r.write("own/c.desktop", read(r, "own/c.desktop") + "Comment=mine\n");
        r.write("sys/c.desktop", entry("c", "prog-c --updated"));
        apps(r).refresh();
        QVERIFY(read(r, "own/a.desktop").contains("prog-a --updated\n"));
        QVERIFY(!QFile::exists(r.path() + "/own/b.desktop"));
        QVERIFY(!read(r, "own/c.desktop").contains("updated"));
        QCOMPARE(apps(r).choose("c", false), QString());
        QCOMPARE(read(r, "own/c.desktop"), entry("c", "prog-c") + "Comment=mine\n");
        QCOMPARE(apps(r).choose("a", false), QString());
        QVERIFY(!QFile::exists(r.path() + "/own/a.desktop"));
    }
    void knowsWhoHasToBeRestarted() {
        const QByteArray with("HOME=/x\0VICTUS_KONTROL=intel\0", 29), without("HOME=/x\0A=1\0", 12), wiped(40, '\0');
        QVERIFY(IntelApps::startedBefore({wiped, without}));
        QVERIFY(!IntelApps::startedBefore({wiped, without, with}));
        QVERIFY(!IntelApps::startedBefore({wiped}));
        QVERIFY(!IntelApps::startedBefore({}));
    }
    void refusesWhatItCannotDo() {
        FakeRoot r;
        r.write("sys/a.desktop", entry("a", "cat"));
        QVERIFY(!apps(r).choose("a", true).isEmpty()); // no driver file
        drivers(r);
        r.write("secret.desktop", entry("s", "cat"));
        r.write("sys/f.desktop", entry("f", "/usr/bin/flatpak run org.f"));
        for (const char *id : {"", "missing", "../secret", "f", ".."}) {
            QVERIFY2(!apps(r).offered(id), id);
            QVERIFY2(!apps(r).choose(id, true).isEmpty(), id);
        }
        QVERIFY(QDir(r.path() + "/own").isEmpty());
        // All or nothing: the second file cannot be written.
        r.write("own/a.desktop", entry("mine", "cat"));
        r.write("desk/a.desktop", entry("icon", "cat"));
        QFile::setPermissions(r.path() + "/desk", QFile::ReadOwner | QFile::ExeOwner);
        QFile::setPermissions(r.path() + "/desk/a.desktop", QFile::ReadOwner);
        QVERIFY(!apps(r).choose("a", true).isEmpty());
        QCOMPARE(read(r, "own/a.desktop"), entry("mine", "cat"));
        QFile::setPermissions(r.path() + "/desk", QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    }
};
QTEST_GUILESS_MAIN(TestIntelApps)
#include "test_intelapps.moc"
