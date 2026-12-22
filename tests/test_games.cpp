#include "fixture.h"
#include "games.h"

#include <unistd.h>

// Zero-separated, as the kernel shows command lines and environments.
static QByteArray z(const QByteArrayList &parts) { return parts.join('\0') + '\0'; }

class Machine : public FakeRoot {
public:
    void process(int pid, const QByteArrayList &args, const QByteArrayList &env = {}, const QString &exe = {}) {
        const QString dir = QString("proc/%1/").arg(pid);
        write(dir + "cmdline", z(args));
        write(dir + "environ", z(env));
        if (!exe.isEmpty())
            QVERIFY(QFile::link(exe, path() + "/" + dir + "exe"));
    }
    void app(const QString &id, const QByteArray &desktop) {
        write(QString("sys/fs/cgroup/user.slice/user-%1.slice/user@%1.service/app.slice/app-%2-7.scope/memory.current")
                  .arg(getuid()).arg(id), "104857600\n");
        write("usr/share/applications/" + id + ".desktop", "[Desktop Entry]\n" + desktop);
    }
    QStringList games(const Settings &s = {}) const { return runningGames(path(), getuid(), s); }
};

class TestGames : public QObject {
    Q_OBJECT
private slots:
    void nothingWithoutGames() {
        Machine m;
        QVERIFY(m.games().isEmpty());
        m.process(10, {"/usr/bin/konsole"}, {"HOME=/home/x"});
        m.process(11, {"nano", "/home/x/steamapps/common/Hades/readme.exe"}, {}, "/usr/bin/nano");
        m.process(12, {});
        QVERIFY(m.games().isEmpty());
    }
    void steam() {
        Machine m;
        // The client alone is not a game.
        m.process(20, {"/home/x/.local/share/Steam/ubuntu12_32/steam"});
        m.app("steam", "Name=Steam\nCategories=Network;FileTransfer;Game;\n");
        QVERIFY(m.games().isEmpty());
        m.process(21, {"/s/ubuntu12_32/reaper", "SteamLaunch", "AppId=1145360", "--",
                       "/s/steamapps/common/SteamLinuxRuntime_sniper/_v2-entry-point", "--verb=waitforexitandrun", "--",
                       "/s/steamapps/common/Proton 10.0/proton", "waitforexitandrun",
                       "/s/steamapps/common/Hades/x64/Hades.exe"});
        m.process(22, {"Z:\\s\\steamapps\\common\\Hades\\x64\\Hades.exe"}, {"SteamAppId=1145360"},
                  "/p/bin/wine64-preloader");
        m.process(23, {"C:\\windows\\system32\\services.exe"}, {"SteamAppId=1145360"}, "/p/bin/wine64-preloader");
        QCOMPARE(m.games(), QStringList{"Hades"});
    }
    void steamWithoutAFolder() {
        Machine m;
        m.process(21, {"reaper", "SteamLaunch", "AppId=99", "--", "/opt/thing/run"});
        QCOMPARE(m.games(), QStringList{"Steam oyunu 99"});
    }
    void lutrisHeroicMinecraft() {
        Machine m;
        m.process(30, {"/usr/bin/python3", "lutris-wrapper"}, {"LUTRIS_GAME_UUID=ab", "GAME_NAME=Celeste"});
        m.process(31, {"C:\\Celeste.exe"}, {"LUTRIS_GAME_UUID=ab", "GAME_NAME=Celeste", "UMU_ID=umu-default",
                                           "SteamAppId=default"}, "/p/wine64-preloader");
        QCOMPARE(m.games(), QStringList{"Celeste"});
        Machine h;
        h.process(40, {"/bin/sh", "umu-run"}, {"HEROIC_APP_NAME=Fortnite1", "UMU_ID=0"});
        QCOMPARE(h.games(), QStringList{"Heroic oyunu"});
        h.process(41, {"Z:\\Games\\Control\\Control_DX12.exe"}, {"HEROIC_APP_NAME=Fortnite1", "UMU_ID=0"});
        QCOMPARE(h.games(), QStringList{"Control_DX12"});
        Machine p;
        p.app("org.prismlauncher.PrismLauncher", "Name=Prism Launcher\nCategories=Game;ActionGame;\n");
        QVERIFY(p.games().isEmpty());
        p.process(50, {"java", "-jar", "x"}, {"INST_ID=1.21", "INST_NAME=Fabric", "INST_MC_DIR=/m"});
        QCOMPARE(p.games(), QStringList{"Minecraft: Fabric"});
    }
    void wine() {
        Machine m;
        m.process(60, {"C:\\windows\\system32\\explorer.exe", "/desktop"}, {}, "/usr/bin/wine64-preloader");
        m.process(61, {"start.exe", "/exec"}, {}, "/usr/bin/wine");
        QVERIFY(m.games().isEmpty());
        m.process(62, {"D:\\Games\\Doom\\DOOM.EXE", "-fast"}, {}, "/usr/bin/wine-preloader");
        QCOMPARE(m.games(), QStringList{"DOOM"});
    }
    void gamePerformance() {
        Machine m;
        m.process(70, {"python3", "/usr/bin/powerprofilesctl", "launch", "-p", "performance", "-r",
                       "Launched with CachyOS game-performance utility", "--", "/opt/quake/quake3", "+map"});
        QCOMPARE(m.games(), QStringList{"quake3"});
    }
    void categoriesAndChoices() {
        Machine m;
        m.app("supertuxkart", "Name=SuperTuxKart\nCategories=Game;ArcadeGame;\n");
        m.app("net.lutris.Lutris", "Name=Lutris\nCategories=Game;PackageManager;\n");
        m.app("heroic", "Name=Heroic Games Launcher\nCategories=Game;\n");
        m.app("blender", "Name=Blender\nCategories=Graphics;\n[Desktop Action x]\nCategories=Game;\n");
        QCOMPARE(m.games(), QStringList{"SuperTuxKart"});
        Settings s;
        s.gameApps = {"Blender"};
        s.notGames = {"SuperTuxKart"};
        QCOMPARE(m.games(s), QStringList{"Blender"});
    }
    void otherUsersAreIgnored() {
        Machine m;
        m.process(21, {"reaper", "SteamLaunch", "AppId=99", "--", "/x"});
        QVERIFY(runningGames(m.path(), getuid() + 1, {}).isEmpty());
    }
    void namesAreTidied() {
        Machine m;
        m.process(30, {"x"}, {"LUTRIS_GAME_UUID=ab", "GAME_NAME=A\nB\x1b[31m" + QByteArray(500, 'c')});
        QCOMPARE(m.games().value(0), "AB[31m" + QString(74, 'c'));
    }
    void watchBridgesShortGaps() {
        GameWatch w;
        QCOMPARE(w.update({}), "");
        QCOMPARE(w.update({"A"}), "A");
        QCOMPARE(w.update({}), "A");
        QCOMPARE(w.update({"B", "A"}), "A");
        QCOMPARE(w.update({}), "A");
        QCOMPARE(w.update({}), "");
        QCOMPARE(w.update({"B"}), "B");
        QCOMPARE(w.update({}, true), "");
    }
};
QTEST_GUILESS_MAIN(TestGames)
#include "test_games.moc"
