#include "gamemode.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <unistd.h>

namespace {

const QString kProfiles = QStringLiteral("org.freedesktop.UPower.PowerProfiles");
const QString kProfilesPath = QStringLiteral("/org/freedesktop/UPower/PowerProfiles");
const QString kDaemon = QStringLiteral("org.victuskontrol.Daemon");
constexpr int kTimeoutMs = 5000;

} // namespace

GameMode::GameMode(QString root)
    : m_root(std::move(root))
    , m_telemetry(m_root)
{
    QDBusConnection bus = QDBusConnection::systemBus();
    bus.connect(kProfiles, kProfilesPath, kProfiles, "ProfileReleased", this, SLOT(onProfileReleased(uint)));
    // A restarted service has forgotten us; ask again at the next check.
    m_services.setConnection(bus);
    m_services.setWatchMode(QDBusServiceWatcher::WatchForOwnerChange);
    m_services.setWatchedServices({kProfiles, kDaemon});
    const auto forget = [this](const QString &name) {
        if (name == kProfiles) {
            m_performanceAsked = false;
            m_hold.reset();
        } else {
            m_fansAsked.clear();
            m_fans.clear();
        }
    };
    // Also when it comes back, because a request in between fails.
    connect(&m_services, &QDBusServiceWatcher::serviceUnregistered, this, forget);
    connect(&m_services, &QDBusServiceWatcher::serviceRegistered, this, forget);
}

void GameMode::check(const Settings &s, bool now)
{
    const std::optional<bool> plugged = m_telemetry.plugged();
    const bool sourceChanged = m_plugged && plugged && m_plugged != plugged;
    m_plugged = plugged;
    // Looking through every process costs power, so on battery only do it when it can lead to something.
    const bool look = s.gameMode && (s.gameOnBattery || plugged.value_or(true));
    m_game = m_watch.update(look ? runningGames(m_root, getuid(), s) : QStringList(), now || !look);
    const bool on = !m_game.isEmpty();
    m_announced = m_announced && on;
    // The desktop picks a profile of its own when the charger comes or goes. Let it, and hold again afterwards.
    holdPerformance(on && s.gamePerformance && !sourceChanged);
    setFans(on && s.gameFan != "keep" ? s.gameFan : QString());

    if (on && !m_announced && (m_hold || !m_fans.isEmpty())) {
        m_announced = true;
        QStringList what;
        if (m_hold)
            what += "performans modu";
        if (!m_fans.isEmpty())
            what += m_fans == "max" ? "fanlar tam hızda" : m_fans == "curve" ? "fanlar eğriyle" : "fanlar sabit devirde";
        if (s.gameNotify)
            Q_EMIT started(m_game + ": " + what.join(", ") + ". Oyun kapanınca eski haline döner.");
    }
}

QString GameMode::status() const
{
    return QString::fromUtf8(QJsonDocument(QJsonObject{
        {"game", m_game}, {"performance", m_hold.has_value()}, {"fans", m_fans}}).toJson(QJsonDocument::Compact));
}

void GameMode::holdPerformance(bool on)
{
    if (on == m_performanceAsked)
        return;
    m_performanceAsked = on;
    QDBusMessage call = QDBusMessage::createMethodCall(kProfiles, kProfilesPath, kProfiles,
                                                       on ? "HoldProfile" : "ReleaseProfile");
    if (on) {
        call << "performance" << m_game << "victus-kontrol";
        const QDBusReply<uint> reply = QDBusConnection::systemBus().call(call, QDBus::Block, kTimeoutMs);
        if (reply.isValid())
            m_hold = reply.value();
        else
            qWarning("performance profile: %s", qPrintable(reply.error().message()));
    } else if (m_hold) {
        call << *m_hold;
        m_hold.reset();
        QDBusConnection::systemBus().call(call, QDBus::Block, kTimeoutMs);
    }
}

void GameMode::onProfileReleased(uint cookie)
{
    // Someone chose another profile during the game. That choice stands until the next game.
    if (m_hold == cookie)
        m_hold.reset();
}

void GameMode::setFans(const QString &mode)
{
    if (mode == m_fansAsked)
        return;
    m_fansAsked = mode;
    QDBusMessage call = QDBusMessage::createMethodCall(kDaemon, "/org/victuskontrol/Daemon",
                                                       "org.victuskontrol.Daemon1", "SetGameFans");
    call << mode;
    const QDBusReply<QString> reply = QDBusConnection::systemBus().call(call, QDBus::Block, kTimeoutMs);
    const QString problem = reply.isValid() ? reply.value() : reply.error().message();
    if (!problem.isEmpty())
        qWarning("fans: %s", qPrintable(problem));
    m_fans = problem.isEmpty() ? mode : QString();
}
