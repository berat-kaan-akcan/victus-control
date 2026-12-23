#include "tray.h"
#include "badge.h"
#include "profiles.h"

#include <QActionGroup>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPixmapCache>
#include <QProcess>
#include <QStandardPaths>

namespace {

constexpr int kPluggedMs = 5000, kBatteryMs = 15000;
const QString kProfiles = QStringLiteral("org.freedesktop.UPower.PowerProfiles");
const QString kProfilesPath = QStringLiteral("/org/freedesktop/UPower/PowerProfiles");

QString settingsDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/victus-kontrol";
}

QDBusMessage daemonCall(const QString &method)
{
    return QDBusMessage::createMethodCall("org.victuskontrol.Daemon", "/org/victuskontrol/Daemon",
                                          "org.victuskontrol.Daemon1", method);
}

} // namespace

Tray::Tray(const QString &root)
    : m_telemetry(root)
{
    // Qt keeps every picture the panel has fetched, up to 10 MB of them. Only the last one is ever needed.
    QPixmapCache::setCacheLimit(128);
    addChoices("Güç modu", "power", {{"low-power", "Sessiz"}, {"balanced", "Dengeli"}, {"performance", "Performans"}});
    addChoices("Fanlar", "fan", {{"auto", "Otomatik"}, {"fixed", "Sabit devir"}, {"curve", "Eğri"}, {"max", "Tam hız"}});
    m_menu.addAction("Victus Kontrol'ü aç", this, &Tray::openApp);
    m_icon.setContextMenu(&m_menu);
    connect(&m_icon, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason why) {
        if (why == QSystemTrayIcon::Trigger)
            openApp();
    });

    QDir().mkpath(settingsDir());
    m_files.addPath(settingsDir());
    connect(&m_files, &QFileSystemWatcher::directoryChanged, this, [this] { readSettings(); draw(); });
    readSettings();
    // The desktop or the app changed the mode: show it at once.
    QDBusConnection::systemBus().connect(kProfiles, kProfilesPath, "org.freedesktop.DBus.Properties",
                                         "PropertiesChanged", this, SLOT(refresh()));
    m_timer.setTimerType(Qt::VeryCoarseTimer);
    connect(&m_timer, &QTimer::timeout, this, &Tray::refresh);
    refresh();
    m_icon.show();
}

void Tray::addChoices(const QString &title, const QString &kind, const QList<std::pair<QString, QString>> &choices)
{
    m_menu.addAction(title)->setEnabled(false);
    auto *group = new QActionGroup(&m_menu);
    for (const auto &[value, text] : choices) {
        QAction *a = group->addAction(m_menu.addAction(text));
        a->setCheckable(true);
        a->setObjectName(kind + ":" + value);
        connect(a, &QAction::triggered, this, [this, kind, value] { choose(kind, value); });
    }
    m_menu.addSeparator();
}

void Tray::check(const QString &kind, const QString &value, bool enabled)
{
    for (QAction *a : m_menu.actions()) {
        if (!a->objectName().startsWith(kind + ":"))
            continue;
        a->setEnabled(enabled);
        if (a->objectName() == kind + ":" + value)
            a->setChecked(true);
    }
}

void Tray::choose(const QString &kind, const QString &value)
{
    QDBusMessage call;
    if (kind == "fan") {
        call = daemonCall("SetFanMode");
        call << value;
    } else {
        call = QDBusMessage::createMethodCall(kProfiles, kProfilesPath, "org.freedesktop.DBus.Properties", "Set");
        call << kProfiles << "ActiveProfile"
             << QVariant::fromValue(QDBusVariant(value == "low-power" ? QStringLiteral("power-saver") : value));
    }
    send(call);
}

void Tray::send(const QDBusMessage &call)
{
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(call), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
        w->deleteLater();
        const QVariant answer = w->reply().arguments().value(0);
        const QString problem = w->isError() ? w->error().message() : answer.toString();
        if (!problem.isEmpty())
            m_icon.showMessage("Mod değiştirilemedi", problem, QSystemTrayIcon::Warning);
        refresh();
    });
}

void Tray::readSettings()
{
    const QString fanMode = m_settings.fanMode;
    m_settings = loadSettings(settingsDir() + "/settings.json");
    if (!m_fanMode.isEmpty())
        m_settings.fanMode = fanMode;
    if (!m_settings.trayIcon)
        QCoreApplication::quit();
    listProfiles();
    if (!m_fanMode.isEmpty())
        readFanMode(); // the app may have changed it together with the file
}

void Tray::listProfiles()
{
    QStringList before, now;
    for (const QAction *a : std::as_const(m_profiles))
        if (a->isCheckable())
            before += a->text();
    for (const Profile &p : std::as_const(m_settings.profiles))
        now += QString(p.name).replace('&', "&&");
    if (before != now) {
        qDeleteAll(m_profiles);
        m_profiles.clear();
        QAction *first = m_menu.actions().value(0);
        const auto insert = [&](QAction *a) {
            m_menu.insertAction(first, a);
            m_profiles.append(a);
        };
        if (!now.isEmpty()) {
            insert(new QAction("Profil", &m_menu));
            m_profiles.first()->setEnabled(false);
        }
        for (int i = 0; i < now.size(); ++i) {
            auto *a = new QAction(now[i], &m_menu);
            a->setCheckable(true);
            a->setObjectName("profile:" + QString::number(i));
            connect(a, &QAction::triggered, this, [this, i] { applyProfile(i); });
            insert(a);
        }
        if (!now.isEmpty()) {
            insert(new QAction(&m_menu));
            m_profiles.last()->setSeparator(true);
        }
    }
    checkProfile();
}

void Tray::checkProfile()
{
    const QString active = "profile:" + QString::number(activeProfile(m_settings, m_now.powerProfile));
    for (QAction *a : std::as_const(m_profiles))
        if (a->isCheckable())
            a->setChecked(a->objectName() == active);
}

void Tray::applyProfile(int index)
{
    const Profile p = m_settings.profiles.value(index);
    m_settings = withProfile(m_settings, p);
    // The window follows the file.
    if (!saveSettings(settingsDir() + "/settings.json", m_settings))
        m_icon.showMessage("Profil kaydedilemedi", settingsDir(), QSystemTrayIcon::Warning);
    if (!p.fan.isEmpty())
        send(daemonCall("SetGameFans") << QString());
    send(daemonCall("ApplySettings") << QString::fromUtf8(settingsToJson(m_settings)));
    if (!p.power.isEmpty() && p.power != m_now.powerProfile)
        choose("power", p.power);
    checkProfile();
}

void Tray::refresh()
{
    m_now = m_telemetry.read();
    m_battery.read(m_now, m_sinceRead.isValid() ? m_sinceRead.elapsed() / 1000.0 : 0);
    m_sinceRead.start();
    const int pause = m_now.plugged.value_or(true) ? kPluggedMs : kBatteryMs;
    if (m_timer.interval() != pause || !m_timer.isActive())
        m_timer.start(pause);
    check("power", m_now.powerProfile);
    checkProfile();
    draw();
    readFanMode();
}

void Tray::readFanMode()
{
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(daemonCall("Status")), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
        const QDBusPendingReply<QString> reply = *w;
        w->deleteLater();
        const QJsonObject status = reply.isError() ? QJsonObject() : QJsonDocument::fromJson(reply.value().toUtf8()).object();
        const QString game = status["gameFans"].toString();
        m_fanMode = game.isEmpty() ? status["fanMode"].toString() : game;
        if (!status.isEmpty())
            m_settings.fanMode = status["fanMode"].toString();
        checkProfile();
        check("fan", m_fanMode, !m_fanMode.isEmpty());
        draw();
    });
}

void Tray::draw()
{
    const auto rounded = [](std::optional<double> v) { return v ? std::optional(qRound(*v)) : std::nullopt; };
    const std::optional<int> temp = rounded(m_now.cpuTemp);
    const QString look = m_settings.trayShows == "temp" ? QString("%1 %2").arg(temp.value_or(-1)).arg(m_now.powerProfile) : "logo";
    if (look != m_drawn) {
        m_drawn = look;
        m_icon.setIcon(m_settings.trayShows == "temp" ? badgeIcon(temp, m_now.powerProfile) : QIcon(QStringLiteral(":/tray/victus-kontrol.svg")));
    }
    static const QMap<QString, QString> power{{"low-power", "Sessiz"}, {"balanced", "Dengeli"}, {"performance", "Performans"}};
    static const QMap<QString, QString> fans{{"auto", "otomatik"}, {"fixed", "sabit devirde"}, {"curve", "eğriyle"}, {"max", "tam hızda"}};
    QStringList tip;
    if (temp)
        tip += QString("İşlemci %1 °C").arg(*temp);
    if (m_now.fan1Rpm && m_now.fan2Rpm)
        tip += *m_now.fan1Rpm + *m_now.fan2Rpm == 0 ? QStringLiteral("Fanlar duruyor")
                                                    : QString("Fanlar %1 / %2 devir").arg(*m_now.fan1Rpm).arg(*m_now.fan2Rpm);
    if (m_now.batteryPercent) {
        QString line = QString("Pil %%1").arg(*m_now.batteryPercent);
        const int stop = m_settings.chargeLimitEnabled ? m_settings.chargeStop : 100;
        if (const auto minutes = m_battery.minutes(stop))
            line += m_battery.discharging() ? QString(", yaklaşık %1 kaldı").arg(durationText(*minutes))
                                            : QString(", yaklaşık %1 sonra %%2").arg(durationText(*minutes)).arg(stop);
        tip += line;
    }
    if (power.contains(m_now.powerProfile))
        tip += power[m_now.powerProfile] + " modu" + (fans.contains(m_fanMode) ? ", fanlar " + fans[m_fanMode] : "");
    if (const QString text = tip.join("\n"); text != m_icon.toolTip())
        m_icon.setToolTip(text);
}

void Tray::openApp()
{
    // In a scope of its own, or it would close together with this icon's service.
    QProcess p;
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.remove("QT_QPA_PLATFORMTHEME"); // meant for this small process only
    p.setProcessEnvironment(env);
    p.setProgram("systemd-run");
    p.setArguments({"--user", "--scope", "--collect", "--quiet", "--slice=app.slice",
                    QString("--unit=app-victus\\x2dkontrol-%1.scope").arg(QDateTime::currentMSecsSinceEpoch()),
                    "victus-kontrol"});
    if (!p.startDetached())
        m_icon.showMessage("Victus Kontrol açılamadı", p.errorString(), QSystemTrayIcon::Warning);
}
