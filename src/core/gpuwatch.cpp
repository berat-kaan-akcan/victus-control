#include "gpuwatch.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QRegularExpression>
#include <QSocketNotifier>
#include <algorithm>
#include <cerrno>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <memory>
#include <sys/fanotify.h>
#include <unistd.h>

namespace {
constexpr int kHoldersSeconds = 3;
constexpr uint kFirstPerson = 1000;
constexpr int kWakeSeconds = 5; // the card needs about one second, and we look every two

QString text(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()).trimmed() : QString();
}

// We ask the card for its temperature while it is awake anyway.
bool isOurs(const GpuUser &u)
{
    return u.program == "nvidia-smi" && (u.unit.startsWith("victusd") || u.unit.contains("victus"));
}
}

GpuUser processAt(const QString &root, qint64 pid)
{
    const QString dir = root + "/proc/" + QString::number(pid);
    GpuUser u{{}, text(dir + "/comm")};
    static const QRegularExpression uid("^Uid:\\s+(\\d+)", QRegularExpression::MultilineOption);
    u.uid = uid.match(text(dir + "/status")).captured(1).toUInt();
    // The outermost unit below the slices: "app-org.kde.konsole-42.scope" and not a tab inside it.
    for (const QString &part : text(dir + "/cgroup").section(u':', -1).split(u'/')) {
        if (part.startsWith("user@") || !(part.endsWith(".scope") || part.endsWith(".service")))
            continue;
        u.unit = part;
        break;
    }
    return u;
}

GpuWatch::GpuWatch(const QString &root) : m_root(root)
{
    const QDir devices(root + "/sys/bus/pci/devices");
    for (const QString &name : devices.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString d = devices.filePath(name);
        if (text(d + "/vendor") == "0x10de" && text(d + "/class").startsWith("0x03")) {
            m_device = d;
            break;
        }
    }
}

QStringList GpuWatch::nodes() const
{
    if (!present())
        return {};
    QStringList out{"/dev/nvidia0", "/dev/nvidiactl"};
    for (const QString &name : QDir(m_device + "/drm").entryList({"card*", "render*"}, QDir::Dirs | QDir::NoDotAndDotDot))
        out += "/dev/dri/" + name;
    return out;
}

void GpuWatch::tick(qint64 now)
{
    if (!present())
        return;
    const QString status = text(m_device + "/power/runtime_status");
    const bool asleep = status == "suspended" || status == "suspending";
    if (!m_known) {
        m_known = true;
        m_asleep = asleep;
        m_started = now;
        return;
    }
    if (asleep == m_asleep)
        return;
    m_asleep = asleep;
    if (asleep) {
        if (m_current >= 0)
            m_wakes[m_current].seconds += now - m_since;
        m_current = -1;
        m_excused = false;
    } else if (!std::exchange(m_excused, false)) {
        const GpuUser user = now - m_candidateTime <= kWakeSeconds ? m_candidate : GpuUser();
        const auto known = std::find_if(m_wakes.begin(), m_wakes.end(), [&](auto &w) { return w.user == user; });
        m_current = int(known - m_wakes.begin());
        if (known == m_wakes.end())
            m_wakes.append({user});
        ++m_wakes[m_current].count;
        m_wakes[m_current].last = now;
    }
    m_candidateTime = 0;
    m_since = now;
}

void GpuWatch::opened(qint64 pid, qint64 now)
{
    tick(now);
    if (!m_asleep)
        return;
    const GpuUser user = processAt(m_root, pid);
    if (user.program.isEmpty())
        return; // gone already
    m_candidate = user;
    m_candidateTime = now;
}

QList<GpuUser> GpuWatch::holders() const
{
    QList<GpuUser> out;
    if (!present())
        return out;
    const QStringList wanted = nodes();
    char target[64];
    for (const QString &pid : QDir(m_root + "/proc").entryList({"[0-9]*"}, QDir::Dirs)) {
        // Reads only where each descriptor leads. Looking at the files themselves could hang on a dead network drive.
        const std::unique_ptr<DIR, int (*)(DIR *)> fds(opendir(QFile::encodeName(m_root + "/proc/" + pid + "/fd").constData()), closedir);
        while (const dirent *fd = fds ? readdir(fds.get()) : nullptr) {
            const ssize_t n = readlinkat(dirfd(fds.get()), fd->d_name, target, sizeof target);
            if (n < 9 || memcmp(target, "/dev/", 5) != 0 || !wanted.contains(QString::fromLatin1(target, n)))
                continue;
            const GpuUser user = processAt(m_root, pid.toLongLong());
            if (!user.program.isEmpty() && !isOurs(user) && !out.contains(user))
                out.append(user);
            break;
        }
    }
    return out;
}

QJsonObject GpuWatch::report(qint64 now, uint viewer)
{
    if (!present())
        return {{"present", false}};
    QList<Wakes> wakes = m_wakes;
    if (m_current >= 0)
        wakes[m_current].seconds += now - m_since;
    std::stable_sort(wakes.begin(), wakes.end(), [](auto &a, auto &b) { return a.count != b.count ? a.count > b.count : a.last > b.last; });
    if (!m_holdersTime || qAbs(now - *m_holdersTime) >= kHoldersSeconds) {
        m_holders = holders();
        m_holdersTime = now;
    }
    const auto hidden = [&](const GpuUser &u) { return viewer != 0 && u.uid >= kFirstPerson && u.uid != viewer; };
    for (Wakes &w : wakes)
        if (hidden(w.user))
            w.user = {"other", "other"};
    QJsonArray wakers, open;
    for (const Wakes &w : std::as_const(wakes))
        wakers.append(QJsonObject{{"unit", w.user.unit}, {"program", w.user.program}, {"count", w.count}, {"seconds", w.seconds}, {"last", w.last}});
    for (const GpuUser &u : std::as_const(m_holders))
        if (!hidden(u))
            open.append(QJsonObject{{"unit", u.unit}, {"program", u.program}});
    const auto seconds = [&](const char *file) { return text(m_device + "/power/" + file).toLongLong() / 1000; };
    return {{"present", true}, {"asleep", m_asleep}, {"since", m_since}, {"started", m_started},
            {"awakeSeconds", seconds("runtime_active_time")}, {"asleepSeconds", seconds("runtime_suspended_time")},
            {"wakers", wakers}, {"holders", open}};
}

OpenWatcher::~OpenWatcher()
{
    if (m_fd >= 0)
        close(m_fd);
}

bool OpenWatcher::watch(const QStringList &files)
{
    if (m_fd < 0) {
        // FAN_REPORT_FID matters: without it the kernel would open the device for us with every message.
        m_fd = fanotify_init(FAN_CLASS_NOTIF | FAN_REPORT_FID | FAN_NONBLOCK | FAN_CLOEXEC, O_RDONLY);
        if (m_fd < 0)
            return false;
    }
    bool any = false;
    for (const QString &file : files)
        any |= fanotify_mark(m_fd, FAN_MARK_ADD, FAN_OPEN, AT_FDCWD, QFile::encodeName(file).constData()) == 0;
    if (any && !m_notifier) {
        m_notifier = new QSocketNotifier(m_fd, QSocketNotifier::Read, this);
        connect(m_notifier, &QSocketNotifier::activated, this, &OpenWatcher::read);
    }
    return any;
}

void OpenWatcher::read()
{
    alignas(fanotify_event_metadata) char buffer[4096];
    ssize_t left;
    while ((left = ::read(m_fd, buffer, sizeof buffer)) > 0) {
        for (auto *e = reinterpret_cast<const fanotify_event_metadata *>(buffer); FAN_EVENT_OK(e, left); e = FAN_EVENT_NEXT(e, left))
            if (e->vers == FANOTIFY_METADATA_VERSION && e->pid > 0)
                Q_EMIT opened(e->pid);
    }
}
