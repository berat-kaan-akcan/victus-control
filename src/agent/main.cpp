#include "memorylimits.h"
#include "settings.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDateTime>
#include <QLocale>
#include <QStandardPaths>
#include <QTimer>
#include <unistd.h>

// Watches for memory shortage in the user's session. Runs only while the setting asks for it.
class Agent : public QObject {
    Q_OBJECT
public:
    Agent(QString root, double threshold, int intervalMs)
        : m_root(std::move(root)), m_policy(threshold)
    {
        m_timer.setTimerType(Qt::VeryCoarseTimer);
        m_timer.setInterval(intervalMs);
        connect(&m_timer, &QTimer::timeout, this, &Agent::check);
        QDBusConnection::sessionBus().connect("org.freedesktop.Notifications", "/org/freedesktop/Notifications",
            "org.freedesktop.Notifications", "ActionInvoked", this, SLOT(onAction(uint, QString)));
        m_timer.start();
    }
    static QString action()
    {
        return loadSettings(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
                            + "/victus-kontrol/settings.json").memoryPressureAction;
    }

private Q_SLOTS:
    void onAction(uint id, const QString &key)
    {
        if (id == m_notification && key == "compress")
            compress(m_offered);
    }

private:
    void check()
    {
        if (!m_policy.alarm(readMemoryPressure(m_root), QDateTime::currentMSecsSinceEpoch()))
            return;
        const QString what = action();
        if (what == "nothing")
            return QCoreApplication::quit();
        const auto apps = readApps(m_root, getuid());
        const auto largest = std::max_element(apps.cbegin(), apps.cend(),
                                              [](auto &a, auto &b) { return a.ramMb < b.ramMb; });
        if (largest == apps.cend())
            return;
        if (what == "limit")
            return compress(largest->name);
        m_offered = largest->name;
        notify("RAM sıkıştı", QString("En çok yer kaplayan: %1, %2 RAM.").arg(largest->name, size(largest->ramMb)),
               {"compress", "Belleğini sıkıştır"});
    }

    void compress(const QString &name)
    {
        for (const AppMemory &app : readApps(m_root, getuid())) {
            if (app.name != name)
                continue;
            const qint64 freed = compressMemory(app, app.ramMb / 4);
            notify("RAM'de yer açıldı", QString("%1 için kullanılmayan %2 sıkıştırıldı. Uygulama açık kaldı.")
                                            .arg(name, size(freed)), {});
        }
    }

    static QString size(qint64 mb)
    {
        return mb >= 1024 ? QLocale(QLocale::Turkish).toString(mb / 1024.0, 'f', 1) + " GB" : QString::number(mb) + " MB";
    }

    void notify(const QString &title, const QString &text, const QStringList &actions)
    {
        QDBusMessage call = QDBusMessage::createMethodCall("org.freedesktop.Notifications",
            "/org/freedesktop/Notifications", "org.freedesktop.Notifications", "Notify");
        call << "Victus Kontrol" << m_notification << "victus-kontrol" << title << text.toHtmlEscaped() << actions
             << QVariantMap{{"desktop-entry", "victus-kontrol"}} << -1;
        const QDBusReply<uint> id = QDBusConnection::sessionBus().call(call, QDBus::Block, 3000);
        if (id.isValid())
            m_notification = id;
        else
            qWarning("notification: %s", qPrintable(id.error().message()));
    }

    QString m_root, m_offered;
    PressurePolicy m_policy;
    QTimer m_timer;
    uint m_notification = 0;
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
    if (Agent::action() == "nothing")
        return 0;
    Agent agent(args.value("root"), args.value("threshold").toDouble(), args.value("interval").toInt());
    return app.exec();
}
#include "main.moc"
