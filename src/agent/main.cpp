#include "gamemode.h"
#include "memorylimits.h"
#include "settings.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusError>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDateTime>
#include <QLocale>
#include <QStandardPaths>
#include <QTimer>
#include <unistd.h>

// Watches for memory shortage and for games in the user's session. Runs only while a setting asks for it.
class Agent : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.victuskontrol.Agent1")
public:
    Agent(QString root, double threshold, int intervalMs)
        : m_root(std::move(root)), m_policy(threshold), m_games(m_root)
    {
        m_timer.setTimerType(intervalMs < 1000 ? Qt::CoarseTimer : Qt::VeryCoarseTimer); // the latter counts in seconds
        m_timer.setInterval(intervalMs);
        connect(&m_timer, &QTimer::timeout, this, [this] { check(); });
        QDBusConnection::sessionBus().connect("org.freedesktop.Notifications", "/org/freedesktop/Notifications",
            "org.freedesktop.Notifications", "ActionInvoked", this, SLOT(onAction(uint, QString)));
        connect(&m_games, &GameMode::started, this, [this](const QString &text) {
            notify(m_gameNotification, "Oyun modu açık", text, {});
        });
        m_timer.start();
        QTimer::singleShot(0, this, [this] { check(); });
    }
    static Settings settings()
    {
        return loadSettings(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
                            + "/victus-kontrol/settings.json");
    }
    static bool wanted(const Settings &s) { return s.gameMode || s.memoryPressureAction != "nothing"; }

public Q_SLOTS:
    // JSON: { game, performance, fans }
    Q_SCRIPTABLE QString Status() { return m_games.status(); }
    // The settings changed; act on them now instead of at the next check.
    Q_SCRIPTABLE void Refresh() { check(true); }

private Q_SLOTS:
    void onAction(uint id, const QString &key)
    {
        if (id == m_notification && key == "compress")
            compress(m_offered);
    }

private:
    void check(bool now = false)
    {
        const Settings s = settings();
        m_games.check(s, now);
        if (!wanted(s))
            return QCoreApplication::quit();
        if (s.memoryPressureAction != "nothing")
            checkMemory(s.memoryPressureAction);
    }

    void checkMemory(const QString &what)
    {
        if (!m_policy.alarm(readMemoryPressure(m_root), QDateTime::currentMSecsSinceEpoch()))
            return;
        const auto apps = readApps(m_root, getuid());
        const auto largest = std::max_element(apps.cbegin(), apps.cend(),
                                              [](auto &a, auto &b) { return a.ramMb < b.ramMb; });
        if (largest == apps.cend())
            return;
        if (what == "limit")
            return compress(largest->name);
        m_offered = largest->name;
        notify(m_notification, "RAM sıkıştı", QString("En çok yer kaplayan: %1, %2 RAM.").arg(largest->name, size(largest->ramMb)),
               {"compress", "Belleğini sıkıştır"});
    }

    void compress(const QString &name)
    {
        for (const AppMemory &app : readApps(m_root, getuid())) {
            if (app.name != name)
                continue;
            const qint64 freed = compressMemory(app, app.ramMb / 4);
            notify(m_notification, "RAM'de yer açıldı", QString("%1 için kullanılmayan %2 sıkıştırıldı. Uygulama açık kaldı.")
                                            .arg(name, size(freed)), {});
        }
    }

    static QString size(qint64 mb)
    {
        return mb >= 1024 ? QLocale(QLocale::Turkish).toString(mb / 1024.0, 'f', 1) + " GB" : QString::number(mb) + " MB";
    }

    // `id` is the notification to replace and receives the new one.
    void notify(uint &id, const QString &title, const QString &text, const QStringList &actions)
    {
        QDBusMessage call = QDBusMessage::createMethodCall("org.freedesktop.Notifications",
            "/org/freedesktop/Notifications", "org.freedesktop.Notifications", "Notify");
        call << "Victus Kontrol" << id << "victus-kontrol" << title << text.toHtmlEscaped() << actions
             << QVariantMap{{"desktop-entry", "victus-kontrol"}} << -1;
        const QDBusReply<uint> reply = QDBusConnection::sessionBus().call(call, QDBus::Block, 3000);
        if (reply.isValid())
            id = reply;
        else
            qWarning("notification: %s", qPrintable(reply.error().message()));
    }

    QString m_root, m_offered;
    PressurePolicy m_policy;
    QTimer m_timer;
    GameMode m_games;
    uint m_notification = 0, m_gameNotification = 0;
};

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QCommandLineParser args;
    args.addOptions({
        {"root", "Directory that holds sys/ and proc/.", "dir", "/"},
        {"threshold", "Memory pressure in percent that counts as a shortage.", "percent", "10"},
        {"interval", "Milliseconds between checks.", "ms", "5000"},
    });
    args.process(app);
    if (!Agent::wanted(Agent::settings()))
        return 0;
    Agent agent(args.value("root"), args.value("threshold").toDouble(), args.value("interval").toInt());
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.registerObject("/org/victuskontrol/Agent", &agent, QDBusConnection::ExportScriptableSlots)
        || !bus.registerService("org.victuskontrol.Agent"))
        qWarning("D-Bus: %s", qPrintable(bus.lastError().message()));
    return app.exec();
}
#include "main.moc"
