#pragma once
#include <QString>
#include <optional>

// The processor's sustained power limit (Intel RAPL) below `root`.
class PowerLimit {
public:
    // The values found before the first change are kept in `savePath`, so they can be put back after a crash too.
    PowerLimit(const QString &root, QString savePath);
    bool present() const { return !m_zone.isEmpty(); }
    // Without a value the limit from before comes back. Checks the hardware each time and writes only on a
    // difference. Empty on success or without the interface, otherwise what went wrong.
    QString apply(std::optional<int> watts);

private:
    bool write(const QString &sustained, const QString &brief) const;

    QString m_zone, m_savePath;
};
