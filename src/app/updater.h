#pragma once
#include "updates.h"

#include <QDateTime>
#include <QObject>
#include <QSet>
#include <QVariantMap>
#include <functional>
#include <qqmlintegration.h>

// Installed driver versions and pending updates. Only looks; installing happens in a terminal.
class Updater : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // package -> version of the installed drivers; "kernel" is the running kernel's package
    Q_PROPERTY(QVariantMap installed READ installed NOTIFY changed)
    // { name, from, to, driver, aur, skipped }
    Q_PROPERTY(QVariantList updates READ updates NOTIFY changed)
    // { name, from, to }
    Q_PROPERTY(QVariantList firmware READ firmware NOTIFY changed)
    Q_PROPERTY(bool checking READ checking NOTIFY changed)
    Q_PROPERTY(QDateTime checkedAt READ checkedAt NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QString restart READ restart NOTIFY changed)
    Q_PROPERTY(QStringList missingModules READ missingModules NOTIFY changed)

public:
    explicit Updater(QObject *parent = nullptr);

    QVariantMap installed() const { return m_installed; }
    QVariantList updates() const;
    QVariantList firmware() const;
    bool checking() const { return m_pending > 0; }
    QDateTime checkedAt() const { return m_checkedAt; }
    QString error() const { return m_error; }
    QString restart() const { return m_restart; }
    QStringList missingModules() const { return m_missing; }

    // Checks when the last result is old or an update has been started since.
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void check();
    Q_INVOKABLE void setSkipped(const QString &package, bool skipped);
    Q_INVOKABLE void install(bool selectedOnly);
    Q_INVOKABLE void installFirmware();

Q_SIGNALS:
    void changed();

private:
    void readInstalled();
    // Reading what is installed must not count as a check, or the first real check would be skipped.
    void run(const QString &program, const QStringList &args, bool isCheck, std::function<void(int, const QByteArray &)> done);
    void openTerminal(const QStringList &command);

    QVariantMap m_installed;
    QList<PackageUpdate> m_updates;
    QList<FirmwareUpdate> m_firmware;
    QByteArray m_repo, m_aur;
    QSet<QString> m_skipped;
    int m_pending = 0; // running checks
    bool m_started = false; // a terminal was opened since the last check
    QDateTime m_checkedAt;
    QString m_error, m_restart;
    QStringList m_missing;
};
