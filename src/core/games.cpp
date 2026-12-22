#include "games.h"
#include "memory.h"
#include "sysfs.h"

#include <QDir>
#include <QFileInfo>
#include <QMap>

namespace {

constexpr int kMissesToEnd = 2;
constexpr int kMaxName = 80;

enum Certainty { ByLauncher, ByWine, ByCommand };

struct Found {
    QString name;
    bool exactName = false;
};

QString tidy(QString name)
{
    name.removeIf([](QChar c) { return c.category() == QChar::Other_Control; });
    return name.trimmed().left(kMaxName);
}

QString baseName(const QString &path)
{
    return path.section(u'\\', -1).section(u'/', -1);
}

// The Windows program a command line runs, without ".exe". Empty for Wine's own helpers.
QString windowsProgram(const QStringList &args)
{
    static const QStringList helpers{"start", "explorer", "services", "conhost", "winedevice", "plugplay", "svchost",
        "rpcss", "tabtip", "wineboot", "winecfg", "winemenubuilder", "rundll32", "iexplore", "steam", "winedbg",
        "msiexec", "regedit", "reg", "cmd", "unitycrashhandler64", "unitycrashhandler32", "crashpad_handler"};
    for (const QString &arg : args) {
        if (!arg.endsWith(".exe", Qt::CaseInsensitive))
            continue;
        QString path = arg.toLower();
        path.replace(u'\\', u'/');
        const QString name = baseName(arg).chopped(4);
        if (!path.contains("/windows/") && !helpers.contains(name.toLower()))
            return name;
    }
    return {};
}

// "steamapps/common/<folder>/" is the closest thing to a title that a Steam command line has.
QString steamFolder(const QStringList &args)
{
    static const QString marker = QStringLiteral("/steamapps/common/");
    QString found;
    for (const QString &arg : args) {
        const qsizetype at = arg.indexOf(marker);
        if (at < 0)
            continue;
        const QString folder = arg.mid(at + marker.size()).section(u'/', 0, 0);
        // Proton and the runtime live there too and come before the game.
        if (!folder.startsWith("Proton") && !folder.startsWith("SteamLinuxRuntime"))
            found = folder;
    }
    return found;
}

QStringList strings(const QByteArray &zeroSeparated)
{
    QStringList out;
    for (const QByteArray &part : zeroSeparated.split('\0'))
        if (!part.isEmpty())
            out += QString::fromUtf8(part);
    return out;
}

} // namespace

QStringList runningGames(const QString &root, uint uid, const Settings &s)
{
    QMap<std::pair<int, QString>, Found> found; // sorted by certainty, one entry per game
    const auto add = [&](Certainty certainty, const QString &id, const QString &name, const QString &fallback) {
        Found &f = found[{certainty, id}];
        if (!f.exactName) {
            f.exactName = !name.isEmpty();
            f.name = f.exactName ? name : f.name.isEmpty() ? fallback : f.name;
        }
    };

    const QDir proc(root + "/proc");
    for (const QString &pid : proc.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString dir = proc.filePath(pid);
        if (!pid.at(0).isDigit() || QFileInfo(dir).ownerId() != uid)
            continue;
        const QStringList args = strings(slurp(dir + "/cmdline"));
        if (args.isEmpty())
            continue;

        // Steam starts everything as: reaper SteamLaunch AppId=<id> -- <command>
        if (args.size() > 2 && args[1] == "SteamLaunch" && args[2].startsWith("AppId=")) {
            const QString id = args[2].mid(6), folder = steamFolder(args);
            add(ByLauncher, "steam:" + id, folder.isEmpty() ? windowsProgram(args) : folder, "Steam oyunu " + id);
            continue;
        }
        QMap<QString, QString> env;
        for (const QString &line : strings(slurp(dir + "/environ"))) {
            for (const char *key : {"LUTRIS_GAME_UUID", "GAME_NAME", "HEROIC_APP_NAME", "INST_ID", "INST_NAME",
                                    "INST_MC_DIR", "UMU_ID", "SteamAppId"})
                if (const QString start = QString::fromLatin1(key) + "="; line.startsWith(start))
                    env[QString::fromLatin1(key)] = line.mid(start.size());
        }
        const QString program = windowsProgram(args);
        if (const QString id = env["LUTRIS_GAME_UUID"]; !id.isEmpty()) {
            add(ByLauncher, "lutris:" + id, env["GAME_NAME"], "Lutris oyunu");
        } else if (const QString id = env["HEROIC_APP_NAME"]; !id.isEmpty()) {
            add(ByLauncher, "heroic:" + id, program, "Heroic oyunu");
        } else if (const QString id = env["INST_ID"]; !id.isEmpty() && !env["INST_MC_DIR"].isEmpty()) {
            add(ByLauncher, "minecraft:" + id, env["INST_NAME"].isEmpty() ? "" : "Minecraft: " + env["INST_NAME"],
                "Minecraft");
        } else if (!env["SteamAppId"].isEmpty() && env["UMU_ID"].isEmpty()) {
            continue; // part of a Steam game that its reaper already stands for
        } else if (!program.isEmpty()) {
            // Wine shows the Windows command line; anything else merely mentions the file.
            const QString exe = baseName(QFileInfo(dir + "/exe").symLinkTarget());
            if (exe.startsWith("wine") || !env["UMU_ID"].isEmpty())
                add(ByWine, program.toLower(), program, {});
        } else if (const qsizetype at = args.indexOf("Launched with CachyOS game-performance utility");
                   at >= 0 && args.value(at + 1) == "--") {
            const QString command = baseName(args.value(at + 2));
            if (!command.isEmpty() && !command.startsWith("wine"))
                add(ByCommand, command, command, {});
        }
    }

    QStringList names;
    for (const AppMemory &app : readApps(root, uid))
        if (s.gameApps.contains(app.name) || app.game)
            names += app.name;
    for (const Found &f : std::as_const(found))
        names += tidy(f.name);
    names.removeDuplicates();
    names.removeIf([&](const QString &n) { return n.isEmpty() || s.notGames.contains(n); });
    return names;
}

QString GameWatch::update(const QStringList &games, bool final)
{
    if (!games.isEmpty()) {
        m_misses = 0;
        if (!games.contains(m_current))
            m_current = games.first();
    } else if (!m_current.isEmpty() && (final || ++m_misses >= kMissesToEnd)) {
        m_misses = 0;
        m_current.clear();
    }
    return m_current;
}
