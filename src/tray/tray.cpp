#include "tray.h"
#include "badge.h"
#include "settings.h"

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
    const Settings s = loadSettings(settingsDir() + "/settings.json");
    if (!s.trayIcon)
        QCoreApplication::quit();
    m_showTemp = s.trayShows == "temp";
}

void Tray::refresh()
{
    m_now = m_telemetry.read();
    const int pause = m_now.plugged.value_or(true) ? kPluggedMs : kBatteryMs;
    if (m_timer.interval() != pause || !m_timer.isActive())
        m_timer.start(pause);
    check("power", m_now.powerProfile);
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
        check("fan", m_fanMode, !m_fanMode.isEmpty());
        draw();
    });
}

void Tray::draw()
{
    const auto rounded = [](std::optional<double> v) { return v ? std::optional(qRound(*v)) : std::nullopt; };
    const std::optional<int> temp = rounded(m_now.cpuTemp);
    const QString look = m_showTemp ? QString("%1 %2").arg(temp.value_or(-1)).arg(m_now.powerProfile) : "logo";
    if (look != m_drawn) {
        m_drawn = look;
        m_icon.setIcon(m_showTemp ? badgeIcon(temp, m_now.powerProfile) : QIcon(QStringLiteral(":/tray/victus-kontrol.svg")));
    }
    static const QMap<QString, QString> power{{"low-power", "Sessiz"}, {"balanced", "Dengeli"}, {"performance", "Performans"}};
    static const QMap<QString, QString> fans{{"auto", "otomatik"}, {"fixed", "sabit devirde"}, {"curve", "eğriyle"}, {"max", "tam hızda"}};
    QStringList tip;
    if (temp)
        tip += QString("İşlemci %1 °C").arg(*temp);
    if (m_now.fan1Rpm && m_now.fan2Rpm)
        tip += *m_now.fan1Rpm + *m_now.fan2Rpm == 0 ? QStringLiteral("Fanlar duruyor")
                                                    : QString("Fanlar %1 / %2 devir").arg(*m_now.fan1Rpm).arg(*m_now.fan2Rpm);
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
