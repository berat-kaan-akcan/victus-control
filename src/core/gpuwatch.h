#pragma once
#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <optional>

class QSocketNotifier;

// A process as a person would look for it: the systemd unit it runs in and its own name.
struct GpuUser {
    QString unit, program;
    uint uid = 0;
    bool operator==(const GpuUser &) const = default;
};
GpuUser processAt(const QString &root, qint64 pid);

// Notes who wakes the NVIDIA card. Never touches the card, so watching cannot wake it.
class GpuWatch {
public:
    explicit GpuWatch(const QString &root);
    bool present() const { return !m_device.isEmpty(); }
    QStringList nodes() const; // the device files that lead to the card
    // Times are seconds since 1970. Call opened() as soon as a process opens one of the nodes: only one that
    // comes while the card sleeps can be the one that wakes it.
    void opened(qint64 pid, qint64 now);
    void tick(qint64 now);
    void computerWoke() { m_excused = true; } // everything wakes up with it
    // Names only programs of `viewer` and of the system; other people's are "other".
    QJsonObject report(qint64 now, uint viewer);
    QList<GpuUser> holders() const; // have the card open right now, awake or not

private:
    struct Wakes {
        GpuUser user; // no program: the card woke without anybody opening it
        int count = 0;
        qint64 seconds = 0, last = 0;
    };
    QString m_root, m_device;
    bool m_known = false, m_asleep = false, m_excused = false;
    qint64 m_since = 0, m_started = 0; // since: when the card fell asleep or woke, 0 if before we looked
    GpuUser m_candidate;
    qint64 m_candidateTime = 0;
    QList<Wakes> m_wakes;
    int m_current = -1; // who woke it this time
    QList<GpuUser> m_holders; // a few seconds old at most, however often somebody asks
    std::optional<qint64> m_holdersTime;
};

// Tells which process opens a file, without opening it.
class OpenWatcher : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    ~OpenWatcher() override;
    bool watch(const QStringList &files); // true when at least one can be watched
    bool active() const { return m_notifier; }
Q_SIGNALS:
    void opened(qint64 pid);

private:
    void read();
    int m_fd = -1;
    QSocketNotifier *m_notifier = nullptr;
};
