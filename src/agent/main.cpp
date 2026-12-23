#include "disks.h"
#include "gamemode.h"
#include "memorylimits.h"
#include "settings.h"
#include "warnings.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusError>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>
#include <unistd.h>

// Watches for memory shortage, games, heat, a low battery, an idle graphics card and a failing disk in the user's session. Runs only while a setting asks for it.
class Agent : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.victuskontrol.Agent1")
    static constexpr qint64 kDisksMs = 10 * 60'000; // UDisks itself looks this often

public:
    // `speed` lets the clock of the warnings run faster, for tests.
    Agent(QString root, double threshold, int intervalMs, QString nvidiaSmi, double speed)
        : m_root(std::move(root)), m_nvidiaSmi(std::move(nvidiaSmi)), m_speed(speed), m_policy(threshold), m_games(m_root), m_telemetry(m_root)
    {
        m_timer.setTimerType(intervalMs < 1000 ? Qt::CoarseTimer : Qt::VeryCoarseTimer); // the latter counts in seconds
        m_timer.setInterval(intervalMs);
        connect(&m_timer, &QTimer::timeout, this, [this] { check(); });
        QDBusConnection::sessionBus().connect("org.freedesktop.Notifications", "/org/freedesktop/Notifications",
            "org.freedesktop.Notifications", "ActionInvoked", this, SLOT(onAction(uint, QString)));
        connect(&m_games, &GameMode::started, this, [this](const QString &text) {
            notify(m_gameNotification, "Oyun modu açık", text, {});
        });
        if (QFile f(ssdState()); f.open(QIODevice::ReadOnly))
            m_ssd = SsdWarning(QJsonDocument::fromJson(f.readAll()).object());
        m_timer.start();
        QTimer::singleShot(0, this, [this] { check(); });
    }
    static Settings settings()
    {
        return loadSettings(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
                            + "/victus-kontrol/settings.json");
    }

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
        if (!watcherNeeded(s))
            return QCoreApplication::quit();
        if (s.memoryPressureAction != "nothing")
            checkMemory(s.memoryPressureAction);
        warn(s);
        if (!s.warnSsd)
            m_sinceDisks.invalidate();
        else if (now || !m_sinceDisks.isValid() || m_sinceDisks.elapsed() * m_speed >= kDisksMs)
            checkDisks(s.warnSsdHealth);
    }

    // The clock of the warnings.
    qint64 time() const { return qint64(QDateTime::currentMSecsSinceEpoch() * m_speed); }

    static QString ssdState()
    {
        return QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + "/victus-kontrol/ssd-warnings.json";
    }

    void checkDisks(int limit)
    {
        m_sinceDisks.start();
        readDisks(this, [this, limit](const QList<Disk> &disks) {
            const QJsonObject before = m_ssd.said();
            for (const Disk &d : disks) {
                SsdWarning next = m_ssd;
                const QString text = next.alarm(d.id, d.health, limit, time());
                uint id = 0; // two disks, two notifications
                // Counts as told only once it was shown.
                if (!text.isEmpty() && notify(id, "SSD uyarısı", disks.size() > 1 ? d.model + ": " + text : text, {}, true))
                    m_ssd = next;
            }
            if (m_ssd.said() == before)
                return;
            QDir().mkpath(QFileInfo(ssdState()).path());
            QSaveFile f(ssdState());
            if (!f.open(QIODevice::WriteOnly) || f.write(QJsonDocument(m_ssd.said()).toJson()) < 0 || !f.commit())
                qWarning("%s: %s", qPrintable(f.fileName()), qPrintable(f.errorString()));
        });
    }

    void warn(const Settings &s)
    {
        // A warning that is switched off forgets what it has seen.
        if (!s.warnHot)
            m_heat = {};
        else if (const auto temp = m_heat.alarm(m_telemetry.cpuTemp(), s.warnHotTemp, time()))
            notify(m_heatNotification, QString("İşlemci %1 °C").arg(*temp),
                   QString("Yarım dakikadır bu kadar sıcak. Hava deliklerinin önü açık mı bak.%1")
                       .arg(s.cpuLimit ? "" : " Güç sayfasından sınır koymak da sıcaklığı düşürür."), {});

        if (!s.warnBattery) {
            m_battery = {};
        } else {
            const auto percent = m_telemetry.batteryPercent();
            if (m_battery.alarm(percent, m_telemetry.plugged(), s.warnBatteryPercent))
                notify(m_batteryNotification, QString("Pil %%1").arg(*percent), "Şarj aletini takma vakti.", {});
        }

        if (!s.warnGpu)
            m_idleGpu = {};
        else if (m_idleGpu.due(m_telemetry.gpuAwake(), m_telemetry.gpuHasScreen(), s.warnGpuMinutes, time())
                 && m_idleGpu.alarm(gpuUtilization(), time()))
            notify(m_gpuNotification, "Ekran kartı boşuna uyanık",
                   QString("%1 dakikadır açık ama iş yapmıyor, pili daha çabuk bitirir. %2").arg(s.warnGpuMinutes).arg(gpuHolders()), {});
    }

    std::optional<int> gpuUtilization() const
    {
        QProcess smi;
        smi.start(m_nvidiaSmi, {"--query-gpu=temperature.gpu,power.draw,utilization.gpu,clocks.gr,memory.used,memory.total",
                                "--format=csv,noheader,nounits"});
        if (!smi.waitForFinished(5000) || smi.exitStatus() != QProcess::NormalExit || smi.exitCode() != 0)
            return std::nullopt;
        return parseNvidiaSmi(smi.readAllStandardOutput()).util;
    }

    // The user's applications that have the card open, as a sentence.
    QString gpuHolders() const
    {
        const QDBusReply<QString> reply = QDBusConnection::systemBus().call(QDBusMessage::createMethodCall(
            "org.victuskontrol.Daemon", "/org/victuskontrol/Daemon", "org.victuskontrol.Daemon1", "GraphicsUse"), QDBus::Block, 5000);
        QStringList names;
        if (reply.isValid()) {
            for (const QJsonValue &h : QJsonDocument::fromJson(reply.value().toUtf8())["holders"].toArray()) {
                const QString unit = h["unit"].toString();
                if (unit.startsWith("app-"))
                    names += appTitle(m_root, unit);
            }
        }
        names.removeDuplicates();
        return names.isEmpty() ? QString("Uyandıranlar Ekran kartı sayfasında yazar.")
                               : QString("Açık tutan: %1.").arg(names.mid(0, 3).join(", "));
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

    // `id` is the notification to replace and receives the new one. `stay`: until the user closes it.
    bool notify(uint &id, const QString &title, const QString &text, const QStringList &actions, bool stay = false)
    {
        QDBusMessage call = QDBusMessage::createMethodCall("org.freedesktop.Notifications",
            "/org/freedesktop/Notifications", "org.freedesktop.Notifications", "Notify");
        call << "Victus Kontrol" << id << "victus-kontrol" << title << text.toHtmlEscaped() << actions
             << QVariantMap{{"desktop-entry", "victus-kontrol"}} << (stay ? 0 : -1);
        const QDBusReply<uint> reply = QDBusConnection::sessionBus().call(call, QDBus::Block, 3000);
        if (reply.isValid())
            id = reply;
        else
            qWarning("notification: %s", qPrintable(reply.error().message()));
        return reply.isValid();
    }

    QString m_root, m_nvidiaSmi, m_offered;
    double m_speed;
    PressurePolicy m_policy;
    QTimer m_timer;
    GameMode m_games;
    Telemetry m_telemetry;
    HeatWarning m_heat;
    BatteryWarning m_battery;
    IdleGpuWarning m_idleGpu;
    SsdWarning m_ssd;
    QElapsedTimer m_sinceDisks;
    uint m_notification = 0, m_gameNotification = 0, m_heatNotification = 0, m_batteryNotification = 0, m_gpuNotification = 0;
};

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QCommandLineParser args;
    args.addOptions({
        {"root", "Directory that holds sys/ and proc/.", "dir", "/"},
        {"threshold", "Memory pressure in percent that counts as a shortage.", "percent", "10"},
        {"interval", "Milliseconds between checks.", "ms", "5000"},
        {"nvidia-smi", "Program that tells how busy the graphics card is.", "file", "nvidia-smi"},
        {"speed", "How many times faster time passes for the warnings.", "factor", "1"},
    });
    args.process(app);
    if (!watcherNeeded(Agent::settings()))
        return 0;
    Agent agent(args.value("root"), args.value("threshold").toDouble(), args.value("interval").toInt(),
                args.value("nvidia-smi"), args.value("speed").toDouble());
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.registerObject("/org/victuskontrol/Agent", &agent, QDBusConnection::ExportScriptableSlots)
        || !bus.registerService("org.victuskontrol.Agent"))
        qWarning("D-Bus: %s", qPrintable(bus.lastError().message()));
    return app.exec();
}
#include "main.moc"
