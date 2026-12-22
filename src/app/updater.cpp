#include "updater.h"

#include <QFile>
#include <QProcess>
#include <QStandardPaths>
#include <QSysInfo>
#include <QTimer>

namespace {
constexpr int kMaxAgeSeconds = 30 * 60;
constexpr int kTimeoutMs = 120'000;
}

Updater::Updater(QObject *parent)
    : QObject(parent)
{
    readInstalled();
}

QVariantList Updater::updates() const
{
    QVariantList out;
    for (const PackageUpdate &u : m_updates)
        out.append(QVariantMap{{"name", u.name}, {"from", u.from}, {"to", u.to}, {"driver", u.driver},
                               {"aur", u.aur}, {"skipped", m_skipped.contains(u.name)}});
    return out;
}

QVariantList Updater::firmware() const
{
    QVariantList out;
    for (const FirmwareUpdate &f : m_firmware)
        out.append(QVariantMap{{"name", f.name}, {"from", f.from}, {"to", f.to}});
    return out;
}

void Updater::run(const QString &program, const QStringList &args, bool isCheck,
                  std::function<void(int, const QByteArray &)> done)
{
    m_pending += isCheck;
    auto *p = new QProcess(this);
    const auto finish = [this, p, isCheck, done](int code) {
        done(code, p->readAllStandardOutput());
        p->deleteLater();
        m_pending -= isCheck;
        Q_EMIT changed();
    };
    connect(p, &QProcess::finished, this, [finish](int code, QProcess::ExitStatus status) {
        finish(status == QProcess::NormalExit ? code : -1);
    });
    connect(p, &QProcess::errorOccurred, this, [finish](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            finish(-1);
    });
    QTimer::singleShot(kTimeoutMs, p, &QProcess::kill);
    p->start(program, args, QIODevice::ReadOnly);
}

void Updater::readInstalled()
{
    const QString kernel = QSysInfo::kernelVersion();
    QFile base("/usr/lib/modules/" + kernel + "/pkgbase");
    const QString kernelPackage = base.open(QIODevice::ReadOnly) ? QString::fromUtf8(base.readAll()).trimmed() : QString();
    QStringList packages{"nvidia-utils", "mesa", "linux-firmware", "intel-ucode"};
    if (!kernelPackage.isEmpty())
        packages.append(kernelPackage);
    run("pacman", QStringList{"-Q"} + packages, false, [this, kernel, kernelPackage](int, const QByteArray &out) {
        m_installed.clear();
        for (const QByteArray &line : out.split('\n'))
            if (const auto parts = line.split(' '); parts.size() == 2)
                m_installed[QString::fromUtf8(parts[0])] = QString::fromUtf8(parts[1]);
        m_installed["kernel"] = kernelPackage;
        m_restart = restartReason("", kernel, m_installed["nvidia-utils"].toString());
        m_missing = kernelsWithoutModules("");
    });
}

void Updater::refresh()
{
    if (m_started || !m_checkedAt.isValid() || m_checkedAt.secsTo(QDateTime::currentDateTime()) > kMaxAgeSeconds)
        check();
}

void Updater::check()
{
    if (checking())
        return;
    m_started = false;
    m_error.clear();
    readInstalled();
    const auto rebuild = [this] { m_updates = parseUpdates(m_repo, m_aur); };
    run("checkupdates", {"--nocolor"}, true, [this, rebuild](int code, const QByteArray &out) {
        if (code == 0 || code == 2) { // 2: nothing to update
            m_repo = code == 0 ? out : QByteArray();
            m_checkedAt = QDateTime::currentDateTime();
        } else {
            m_error = QStandardPaths::findExecutable("checkupdates").isEmpty()
                ? tr("Güncellemeler denetlenemedi. pacman-contrib paketini kur.")
                : tr("Güncellemeler denetlenemedi. İnternet bağlantını kontrol edip yeniden dene.");
        }
        rebuild();
    });
    const QString aurHelper = !QStandardPaths::findExecutable("paru").isEmpty() ? "paru" : "yay";
    if (!QStandardPaths::findExecutable(aurHelper).isEmpty())
        run(aurHelper, {"-Qua"}, true, [this, rebuild](int, const QByteArray &out) {
            m_aur = out;
            rebuild();
        });
    if (!QStandardPaths::findExecutable("fwupdmgr").isEmpty())
        run("fwupdmgr", {"get-updates", "--json"}, true, [this](int, const QByteArray &out) {
            m_firmware = parseFirmwareUpdates(out);
        });
    Q_EMIT changed();
}

void Updater::setSkipped(const QString &package, bool skipped)
{
    if (skipped)
        m_skipped.insert(package);
    else
        m_skipped.remove(package);
    Q_EMIT changed();
}

void Updater::install(bool selectedOnly)
{
    QStringList skipped;
    if (selectedOnly)
        for (const PackageUpdate &u : std::as_const(m_updates))
            if (!u.aur && m_skipped.contains(u.name))
                skipped.append(u.name);
    openTerminal(updateCommand(skipped, !QStandardPaths::findExecutable("arch-update").isEmpty()));
}

void Updater::installFirmware() { openTerminal({"fwupdmgr", "update"}); }

void Updater::openTerminal(const QStringList &command)
{
    QStringList terminal;
    for (const QStringList &t : {QStringList{"konsole", "--separate", "-e"}, {"alacritty", "-e"}, {"kitty"},
                                 {"gnome-terminal", "--"}, {"xterm", "-e"}})
        if (terminal.isEmpty() && !QStandardPaths::findExecutable(t.first()).isEmpty())
            terminal = t;
    if (terminal.isEmpty()) {
        m_error = tr("Terminal bulunamadı. Şunu kendin çalıştır: %1").arg(command.join(' '));
        Q_EMIT changed();
        return;
    }
    // In a scope of its own: closing this window must never interrupt a running update.
    const QStringList args = QStringList{"--user", "--scope", "--collect", "--quiet", "--slice=app.slice"} + terminal
        + QStringList{"bash", "-c", "\"$@\"; echo; read -rsn1 -p \"Bitti. Kapatmak için bir tuşa bas.\"", "victus-kontrol"}
        + command;
    m_started = QProcess::startDetached("systemd-run", args);
    if (!m_started)
        m_error = tr("Terminal açılamadı.");
    Q_EMIT changed();
}
