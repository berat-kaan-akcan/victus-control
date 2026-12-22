#pragma once
#include <QList>
#include <QString>
#include <QStringList>

struct IntelApp {
    QString id, name;
    bool operator==(const IntelApp &) const = default;
};

// Makes chosen applications start with the Intel drivers only, so they never open the NVIDIA card.
//
// The choice lives in the application's desktop entries, because that is what every menu, panel and link starts.
// An entry of the system is copied to the user's directory first. Each change is marked and can be undone exactly.
class IntelApps {
public:
    struct Places {
        QStringList own;    // the user's: the first gets the copies, in the others only existing files are changed
        QStringList system; // never written
        QString egl = QStringLiteral("/usr/share/glvnd/egl_vendor.d/50_mesa.json");
        QString vulkan = QStringLiteral("/usr/share/vulkan/icd.d");
    };
    explicit IntelApps(Places p) : m_places(std::move(p)) {}

    // Is there an entry we could change? Not for Flatpaks: they bring their own drivers.
    bool offered(const QString &id) const;
    QList<IntelApp> chosen() const;
    // Also changes the other entries that start the same program. Empty on success, or what went wrong.
    QString choose(const QString &id, bool on) const;
    // Follows updates of the system's entries, and forgets applications that were uninstalled.
    void refresh() const;

    // Was this application, given the environment of each of its processes, started before it was chosen?
    // Browsers wipe their own environment, so only processes that still have one count.
    static bool startedBefore(const QList<QByteArray> &environments);

private:
    QByteArray prefix() const;
    QString find(const QString &id) const;
    Places m_places;
};
