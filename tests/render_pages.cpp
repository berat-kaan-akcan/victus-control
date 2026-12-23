#include "backend.h"
#include "ui.h"
#include "updater.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusVariant>
#include <QGuiApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QSignalSpy>
#include <QTest>
#include <QtQml/QQmlExtensionPlugin>

Q_IMPORT_QML_PLUGIN(VictusKontrolPlugin)

static int warnings = 0;

static QQuickItem *findItem(QQuickItem *from, const QString &name)
{
    if (from->objectName() == name)
        return from;
    for (QQuickItem *child : from->childItems())
        if (QQuickItem *hit = findItem(child, name))
            return hit;
    return nullptr;
}

// Drags the handle of the first dial from its place to the 12 o'clock position (2900 rpm).
static bool dialWorks(QQuickWindow *window, Backend *backend)
{
    QQuickItem *dial = findItem(window->contentItem(), "dial1");
    QQuickItem *handle = dial ? findItem(dial, "dialHandle") : nullptr;
    if (!handle)
        return false;
    const QPoint from = handle->mapToScene({handle->width() / 2, handle->height() / 2}).toPoint();
    const QPoint top = dial->mapToScene({dial->width() / 2, 14}).toPoint();
    QTest::mousePress(window, Qt::LeftButton, {}, from);
    QTest::mouseMove(window, (from + top) / 2);
    QTest::mouseMove(window, top);
    QTest::mouseRelease(window, Qt::LeftButton, {}, top);
    const QVariantMap s = backend->settings();
    fprintf(stderr, "dial drag: %d / %d\n", s["fixedRpm1"].toInt(), s["fixedRpm2"].toInt());
    return s["fixedRpm1"].toInt() == 2900 && s["fixedRpm2"].toInt() == 2900; // linked fans move together
}

static int curvePercent(Backend *b, int index)
{
    return b->settings()["fanCurve1"].toList().at(index).toMap()["percent"].toInt();
}

// Scrolls the lists and the page around the item until it can be seen, as a person would.
static void reveal(QQuickWindow *window, QQuickItem *item)
{
    QTest::qWait(50);
    for (QQuickItem *p = item->parentItem(); p; p = p->parentItem()) {
        if (!p->property("contentY").isValid())
            continue;
        const double y = item->mapToItem(p, {0, item->height() / 2}).y();
        const double end = std::max(0.0, p->property("contentHeight").toDouble() - p->height());
        if (y < 30 || y > p->height() - 30)
            p->setProperty("contentY", std::clamp(p->property("contentY").toDouble() + y - p->height() / 2, 0.0, end));
    }
    Q_UNUSED(window)
    QTest::qWait(50);
}

// Drags the 70 °C point to the bottom; it must follow the mouse but stop at the 40 % floor.
static bool dragWorks(QQuickWindow *window, Backend *backend)
{
    QQuickItem *point = findItem(window->contentItem(), "curvePoint3");
    if (!point)
        return false;
    reveal(window, point);
    const int before = curvePercent(backend, 3);
    const QPoint start = point->mapToScene({point->width() / 2, point->height() / 2}).toPoint();
    QTest::mousePress(window, Qt::LeftButton, {}, start);
    QTest::mouseMove(window, start - QPoint(0, 40));
    const int raised = curvePercent(backend, 3);
    QTest::mouseMove(window, start + QPoint(0, 400));
    QTest::mouseRelease(window, Qt::LeftButton, {}, start + QPoint(0, 400));
    const int lowered = curvePercent(backend, 3);
    fprintf(stderr, "curve drag: %d -> %d -> %d\n", before, raised, lowered);
    return raised > before && lowered == 40;
}

// Usage: render_pages <output dir> [width height]
int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // never touch the user's real settings
    if (!qEnvironmentVariableIsSet("VICTUS_TEST_BUS")) {
        fprintf(stderr, "Start this through tests/render.sh, or it would control the real fans.\n");
        return 7;
    }
    qputenv("DBUS_SYSTEM_BUS_ADDRESS", qgetenv("VICTUS_TEST_BUS"));
    QGuiApplication app(argc, argv);
    setupUi(app);
    const QDir out(argc > 1 ? argv[1] : ".");

    QQmlApplicationEngine engine;
    QObject::connect(&engine, &QQmlEngine::warnings, [](const QList<QQmlError> &list) {
        for (const QQmlError &e : list) {
            ++warnings;
            fprintf(stderr, "%s\n", qPrintable(e.toString()));
        }
    });
    engine.loadFromModule("VictusKontrol", "Main");
    if (engine.rootObjects().isEmpty())
        return 2;
    auto *backend = engine.singletonInstance<Backend *>("VictusKontrol", "Backend");
    QFile::remove(QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + "/victus-kontrol/settings.json");
    QFile modes(QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + "/powerdevilrc");
    QDir().mkpath(QFileInfo(modes).path());
    if (modes.open(QIODevice::WriteOnly))
        modes.write("[AC][Performance]\nPowerProfile=performance\n[Battery][Performance]\nPowerProfile=power-saver\n"
                    "[Battery][RunScript]\nProfileLoadCommand=kscreen-doctor output.eDP-1.mode.1920x1080@60\n");
    modes.close();
    if (!QTest::qWaitFor([&] { return backend->serviceRunning(); }, 5000)) {
        fprintf(stderr, "the test service did not answer\n");
        return 7;
    }
    backend->set("fanMode", "curve");
    for (int i = 0; i < 6; ++i)
        backend->setCurvePoint(1, i, QList{0, 20, 35, 50, 75, 100}[i]);
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    window->resize(argc > 3 ? atoi(argv[2]) : 1000, argc > 3 ? atoi(argv[3]) : 680);

    // Saves a picture. In a window of normal size no page may need scrolling, whatever is chosen on it.
    int tooTall = 0;
    const auto shoot = [&](const QString &name) {
        const auto *view = findItem(window->contentItem(), "page")->property("item").value<QQuickItem *>();
        const double needed = view->property("contentHeight").toDouble();
        if (window->width() > 900) {
            const bool fits = needed <= view->height();
            // The two longest may scroll in a smaller window.
            tooTall += !fits && (window->height() >= 760 || name != "ProfilesPage-full");
            fprintf(stderr, "%s: %s needs %.0f of %.0f\n", fits ? "fits" : "TOO TALL", qPrintable(name), needed, view->height());
        }
        const QImage img = window->grabWindow();
        return !img.isNull() && img.save(out.filePath(name + ".png"));
    };

    const auto click = [&](const char *name) {
        QQuickItem *item = findItem(window->contentItem(), QString::fromLatin1(name));
        if (!item)
            return false;
        reveal(window, item);
        QTest::mouseClick(window, Qt::LeftButton, {}, item->mapToScene({item->width() / 2, item->height() / 2}).toPoint());
        QTest::qWait(200);
        return true;
    };
    for (const char *page : {"OverviewPage", "ProfilesPage", "FansPage", "GamesPage", "KeyboardPage", "BatteryPage", "MemoryPage", "DiskPage",
                             "PowerPage", "GraphicsPage", "DriversPage", "WarningsPage", "SettingsPage"}) {
        QMetaObject::invokeMethod(window, "openPage", Q_ARG(QVariant, QString::fromLatin1(page)));
        QTest::qWait(QByteArray(page) == "OverviewPage" ? 6500 : 700);
        if (!shoot(QString::fromLatin1(page)))
            return 3;
        if (QByteArray(page) == "OverviewPage") {
            // On the charger in the quiet mode. Choosing another mode for the charger works at once, one for the
            // battery changes nothing now, and a mode set by someone else is seen without waiting for the next reading.
            backend->setRoot(qEnvironmentVariable("VICTUS_TEST_ROOT"));
            const auto choose = [&](const char *source, const char *mode) {
                QQuickItem *row = findItem(window->contentItem(), QString::fromLatin1(source));
                QQuickItem *item = row ? findItem(row, QString("choice-") + mode) : nullptr;
                if (!item)
                    return false;
                reveal(window, item);
                QTest::mouseClick(window, Qt::LeftButton, {}, item->mapToScene({item->width() / 2, item->height() / 2}).toPoint());
                return true;
            };
            // Just after a reading, so the next one, two seconds later, cannot hide a missing update.
            const auto afterReading = [&] { QSignalSpy(backend, &Backend::sampled).wait(3000); };
            const auto shows = [&](const char *mode) { return QTest::qWaitFor([&] { return backend->powerProfile() == mode; }, 500); };
            const bool started = shows("low-power");
            afterReading();
            const bool chosen = choose("pluggedModes", "balanced") && shows("balanced");
            const bool rested = choose("batteryModes", "performance") && !shows("performance") && choose("batteryModes", "low-power");
            QDBusMessage set = QDBusMessage::createMethodCall("org.freedesktop.UPower.PowerProfiles", "/org/freedesktop/UPower/PowerProfiles",
                                                              "org.freedesktop.DBus.Properties", "Set");
            set << "org.freedesktop.UPower.PowerProfiles" << "ActiveProfile" << QVariant::fromValue(QDBusVariant(QStringLiteral("performance")));
            afterReading();
            QDBusConnection::systemBus().call(set);
            const bool followed = shows("performance");
            fprintf(stderr, "mode per source: start %d, chosen %d, other source %d, followed %d\n", started, chosen, rested, followed);
            if (!started || !chosen || !rested || !followed)
                return 23;
            backend->setRoot("/");
        }
        if (QByteArray(page) == "ProfilesPage") {
            const QVariantMap before = backend->settings();
            const auto profiles = [&] { return backend->settings()["profiles"].toList(); };
            // One click changes everything, and a change to the profile that is on works at once.
            if (!click("profile-0") || backend->settings()["cpuWatts"] != 35 || backend->settings()["keyboardBrightness"] != 40
                || backend->settings()["fanMode"] != "auto")
                return 17;
            if (!click("profile-1") || backend->settings()["keyboardColor"] != "#ff0000" || backend->settings()["fanMode"] != "curve")
                return 17;
            backend->setProfile(1, "power", ""); // the real power mode of this computer is none of the test's business
            QTest::qWait(300);
            if (!findItem(window->contentItem(), "profile-1")->property("on").toBool()) {
                fprintf(stderr, "the chosen profile is not shown as active\n");
                return 17;
            }
            shoot("ProfilesPage-chosen");
            backend->setProfile(1, "power", "performance");
            // The longest it can get: every choice made and the most profiles.
            backend->setProfile(1, "fan", "fixed");
            for (int i = 0; i < 3; ++i)
                if (!click("addProfile"))
                    return 17;
            if (profiles().size() != 6)
                return 17;
            QTest::qWait(300);
            shoot("ProfilesPage-full");
            for (int i = 5; i > 2; --i) {
                if (!click("removeProfile") || profiles().size() != i + 1 || !click("removeProfile") || profiles().size() != i)
                    return 17;
                if (i > 3)
                    click(qPrintable(QString("profile-%1").arg(i - 1)));
            }
            // Written by the icon beside the clock: the window follows.
            const QString file = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + "/victus-kontrol/settings.json";
            QTest::qWait(400);
            Settings s = loadSettings(file);
            s.keyboardBrightness = 70;
            saveSettings(file, s);
            if (!QTest::qWaitFor([&] { return backend->settings()["keyboardBrightness"] == 70; }, 2000))
                return 17;
            for (const char *key : {"cpuLimit", "cpuWatts", "cpuWattsBattery", "fanMode", "keyboardOn", "keyboardBrightness", "keyboardColor"})
                backend->set(key, before[key]);
            QTest::qWait(300);
        }
        if (QByteArray(page) == "GraphicsPage") {
            const qint64 now = QDateTime::currentSecsSinceEpoch();
            const auto user = [&](const char *unit, const char *program, int count) {
                return QString("{\"unit\":\"%1\",\"program\":\"%2\",\"count\":%3,\"seconds\":%4,\"last\":%5}")
                    .arg(unit, program).arg(count).arg(count * 21).arg(now - 4000 / count);
            };
            const auto show = [&](const QStringList &wakers, const QStringList &holders) {
                backend->readGpuUse(QString("{\"present\":true,\"watching\":true,\"asleep\":true,\"since\":%1,\"started\":%2,\"awakeSeconds\":3480,"
                                            "\"asleepSeconds\":82621,\"wakers\":[%3],\"holders\":[%4]}")
                                        .arg(now - 720).arg(now - 20000).arg(wakers.join(','), holders.join(',')).toUtf8());
                QTest::qWait(100);
            };
            const QString blender = user("app-test-1.scope", "blender", 14), unknown = user("", "", 3), video = user("app-mpv-7.scope", "mpv", 2);
            show({blender, unknown, video}, {user("nvidia-powerd.service", "nvidia-powerd", 1), video});
            shoot("GraphicsPage-list");
            const QQuickItem *waker = findItem(window->contentItem(), "waker-blender");
            if (!waker || waker->property("name") != "test (blender)" || waker->property("figure") != "14 kez"
                || findItem(window->contentItem(), "wakeCount")->property("value") != "19 kez")
                return 19;
            if (backend->gpuUse()["holders"].toList().first().toMap()["program"] != "mpv")
                return 19; // applications come before parts of the system
            // One click changes the entry that starts it, another takes the change back.
            const QString copy = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/applications/test.desktop";
            if (!copy.startsWith(qEnvironmentVariable("VICTUS_TEST_ROOT")) || !click("intel-test") || !QFile::exists(copy)
                || backend->intelApps().size() != 1 || !findItem(window->contentItem(), "chosen-test"))
                return 19;
            shoot("GraphicsPage-intel");
            if (!click("nvidia-test") || QFile::exists(copy) || !backend->intelApps().isEmpty())
                return 19;
            show(QStringList(9, blender), QStringList(9, video)); // a long day must not make the page scroll
            shoot("GraphicsPage-long");
        }
        if (QByteArray(page) == "DiskPage") {
            const QVariantMap disk = backend->disks().value(0).toMap();
            if (backend->disks().size() != 1 || disk["hoursLeft"] != 27184 || findItem(window->contentItem(), "diskHealth")->property("value") != "%88")
                return 21;
        }
        if (QByteArray(page) == "WarningsPage") {
            if (!click("warnHot") || backend->settings()["warnHot"].toBool())
                return 20;
            QTest::qWait(100);
            shoot("WarningsPage-off");
            if (!click("warnHot") || !backend->settings()["warnHot"].toBool())
                return 20;
            if (!click("warnSsd") || backend->settings()["warnSsd"].toBool() || !click("warnSsd") || !backend->settings()["warnSsd"].toBool())
                return 20;
        }
        if (QByteArray(page) == "BatteryPage") {
            // A pretend computer: on the charger, on battery, charging.
            const QString root = qEnvironmentVariable("VICTUS_TEST_ROOT"), battery = root + "/sys/class/power_supply/BAT1/";
            const auto write = [](const QString &path, const QByteArray &text) {
                QFile f(path);
                return f.open(QIODevice::WriteOnly) && f.write(text) == text.size();
            };
            const auto left = [&] { return findItem(window->contentItem(), "timeLeft")->property("value").toString(); };
            const auto points = [&](const char *chart) { return findItem(window->contentItem(), chart)->property("points").toList().size(); };
            const auto see = [&](const QByteArray &status, const QByteArray &uw, const QString &expected, const char *picture) {
                const bool ok = write(battery + "status", status) && write(battery + "power_now", uw);
                backend->setRoot(root);
                QTest::qWait(600);
                shoot(picture);
                fprintf(stderr, "battery %s: %s\n", status.constData(), qPrintable(left()));
                const QString title = findItem(window->contentItem(), "timeLeft")->property("title").toString();
                return ok && left() == expected && title == (status == "Charging" ? "Sınıra kadar" : status == "Discharging" ? "Kalan süre" : "Fişten çekersen");
            };
            if (!see("Not charging", "0", "4 sa 5 dk", "BatteryPage-plugged") || points("healthChart") < 50 || points("chargeChart") < 3
                || !click("choice-week") || points("chargeChart") < 100
                || !see("Discharging", "12000000", "4 sa 5 dk", "BatteryPage-battery"))
                return 18;
            write(battery + "energy_now", "30000000");
            if (!see("Charging", "60000000", "12 dk", "BatteryPage-charging"))
                return 18;
            QMetaObject::invokeMethod(window, "openPage", Q_ARG(QVariant, QStringLiteral("OverviewPage")));
            QTest::qWait(400);
            shoot("OverviewPage-charging");
            write(battery + "energy_now", "49070000");
            write(battery + "status", "Not charging");
            backend->setRoot("/");
            QTest::qWait(200);
        }
        if (QByteArray(page) == "KeyboardPage") {
            backend->setRoot(qEnvironmentVariable("VICTUS_TEST_ROOT")); // plugged in: effects rest on battery
            QTest::qWait(200);
            if (backend->hotkey()["other"] != "Deneme")
                return 22;
            for (const char *action : {"power", "_launch", "", "fans"}) {
                if (!click(QByteArray("choice-").append(action).constData()))
                    return 22;
                QTest::qWait(200);
                if (backend->hotkey()["action"] != action || backend->hotkey()["other"] != "")
                    return 22;
            }
            shoot("KeyboardPage-key");
            QQuickItem *red = findItem(window->contentItem(), "swatch#ff0000");
            if (!red)
                return 8;
            reveal(window, red);
            QTest::mouseClick(window, Qt::LeftButton, {}, red->mapToScene({20, 20}).toPoint());
            QTest::qWait(500);
            shoot("KeyboardPage-red");
            fprintf(stderr, "swatch: %s\n", qPrintable(backend->settings()["keyboardColor"].toString()));
            if (backend->settings()["keyboardColor"].toString() != "#ff0000")
                return 8;
            for (const char *effect : {"breathe", "temperature", "cycle"}) {
                QQuickItem *choice = findItem(window->contentItem(), QString("choice-") + effect);
                if (!choice)
                    return 14;
                reveal(window, choice);
                QTest::mouseClick(window, Qt::LeftButton, {}, choice->mapToScene({20, 20}).toPoint());
                QTest::qWait(500);
                if (backend->settings()["keyboardEffect"].toString() != effect)
                    return 14;
                shoot(QString("KeyboardPage-%1").arg(effect));
            }
            const QQuickItem *preview = findItem(window->contentItem(), "keyboardPreview");
            const QVariant before = preview->property("light");
            QTest::qWait(600);
            fprintf(stderr, "cycle: %s -> %s\n", qPrintable(before.toString()), qPrintable(preview->property("light").toString()));
            if (preview->property("light") == before)
                return 14; // the drawing stands still
            backend->setRoot("/");
        }
        if (QByteArray(page) == "FansPage") {
            if (!dragWorks(window, backend))
                return 4;
            backend->setFixedRpm(1, 3600);
            backend->set("fanMode", "fixed");
            QTest::qWait(700);
            shoot("FansPage-fixed");
            if (!dialWorks(window, backend))
                return 5;
        }
    }
    // Skipping a package and pressing the button must ask for exactly that; render.sh prints the call.
    QMetaObject::invokeMethod(window, "openPage", Q_ARG(QVariant, QStringLiteral("DriversPage")));
    QTest::qWait(500);
    if (engine.singletonInstance<Updater *>("VictusKontrol", "Updater")->updates().size() != 11) {
        fprintf(stderr, "opening the page did not check for updates\n");
        return 10;
    }
    if (!click("installButton") || !click("firmwareButton"))
        return 10;
    backend->set("updateMode", "selected");
    QTest::qWait(200);
    if (!click("pick-mesa"))
        return 10;
    QTest::qWait(100);
shoot("DriversPage-selected");
    if (!click("installButton"))
        return 10;
    QMetaObject::invokeMethod(window, "openPage", Q_ARG(QVariant, QStringLiteral("SettingsPage")));
    QTest::qWait(300);
    shoot("SettingsPage-selected");
    QMetaObject::invokeMethod(window, "openPage", Q_ARG(QVariant, QStringLiteral("PowerPage")));
QTest::qWait(200);
    if (!click("cpuLimit") || !click("gpuLimit")
        || !QTest::qWaitFor([&] { return backend->service()["cpuLimit"] == "on" && backend->service()["gpuLimit"] == 2000; }, 4000))
        return 12;
    QTest::qWait(200);
    shoot("PowerPage-limits");
    // The icon beside the clock changes the mode behind the window's back; the window has to follow.
    QDBusMessage other = QDBusMessage::createMethodCall("org.victuskontrol.Daemon", "/org/victuskontrol/Daemon",
                                                        "org.victuskontrol.Daemon1", "SetFanMode");
    other << "curve";
    QDBusConnection::systemBus().call(other);
    if (!QTest::qWaitFor([&] { return backend->settings()["fanMode"] == "curve"; }, 4000))
        return 13;
    backend->set("fanMode", "fixed");
    // The game's fan mode reaches the service, a mode picked by hand ends it, and "not a game" ends the rest.
    QMetaObject::invokeMethod(window, "openPage", Q_ARG(QVariant, QStringLiteral("GamesPage")));
    backend->set("gameFan", "max");
    const auto gameFans = [&] { return backend->service()["gameFans"].toString(); };
    if (!QTest::qWaitFor([&] { return gameFans() == "max"; }, 4000))
        return 11;
    if (!click("addGame"))
        return 11;
    const QString first = backend->apps().value(0).toMap()["name"].toString();
    if (!click(qPrintable("yes-" + first)) || backend->settings()["gameApps"].toStringList() != QStringList{first})
        return 11;
    shoot("GamesPage-adding");
    QMetaObject::invokeMethod(window, "openPage", Q_ARG(QVariant, QStringLiteral("FansPage")));
    QTest::qWait(300);
    shoot("FansPage-game");
    backend->set("fanMode", backend->settings()["fanMode"]);
    if (!QTest::qWaitFor([&] { return gameFans().isEmpty(); }, 4000))
        return 11;
    QMetaObject::invokeMethod(window, "openPage", Q_ARG(QVariant, QStringLiteral("GamesPage")));
    QTest::qWait(300);
    if (!click("no-Hades") || !QTest::qWaitFor([&] { return backend->game()["game"].toString().isEmpty(); }, 4000))
        return 11;
    fprintf(stderr, "game mode: follows, yields and stops\n");
    const auto limitOf = [&] { return backend->apps().value(0).toMap()["limit"].toInt(); };
    QMetaObject::invokeMethod(window, "openPage", Q_ARG(QVariant, QStringLiteral("MemoryPage")));
    QTest::qWait(300);
    if (!click("cleanRam") || !QTest::qWaitFor([&] { return backend->cleaning().contains("after"); }, 4000))
        return 16;
    QTest::qWait(100);
    shoot("MemoryPage-cleaned");
    const QString error = backend->error(); // limits need systemd, which the private bus does not have
    for (const bool limited : {true, false}) {
        QQuickItem *button = findItem(window->contentItem(), "limit-" + backend->apps().value(0).toMap()["name"].toString());
        if (!button)
            return 9;
        QTest::mouseClick(window, Qt::LeftButton, {}, button->mapToScene({button->width() / 2, 17}).toPoint());
        fprintf(stderr, "limit: %d MB\n", limitOf());
        if ((limitOf() > 0) != limited)
            return 9;
        QTest::qWait(150);
        if (limited)
            shoot("MemoryPage-limit");
    }
    if (!error.isEmpty()) {
        fprintf(stderr, "error: %s\n", qPrintable(error));
        return 6;
    }
    fprintf(stderr, "QML warnings: %d\n", warnings);
    return warnings ? 1 : tooTall ? 15 : 0;
}
