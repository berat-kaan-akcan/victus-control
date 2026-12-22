#pragma once
#include "memory.h"

#include <QString>
#include <QStringList>

constexpr int kMinLimitMb = 512;

struct MemoryLimit {
    QString name;
    int mb = 0;
    bool operator==(const MemoryLimit &) const = default;
};

// The drop-in directory that covers this unit and the ones a later start of the same application gets.
QString limitDropIn(const QString &unit);
// Limits are systemd drop-ins below `unitDir` (~/.config/systemd/user), so they hold without us running.
QList<MemoryLimit> readMemoryLimits(const QString &unitDir);
// Sets MemoryHigh for the units and for every unit already limited under this name. 0 removes the limit.
// Empty on success. systemd has to reload afterwards.
QString writeMemoryLimit(const QString &unitDir, const QString &name, const QStringList &units, int mb);

// Asks the kernel to compress this much of the application's least used memory. Returns the MB that left RAM.
qint64 compressMemory(const AppMemory &app, qint64 mb);
// Compresses whatever each unit of the application holds above the limit.
void compressToLimit(const AppMemory &app, int limitMb);

// Decides when memory is short enough to act, from "some avg10" in /proc/pressure/memory.
class PressurePolicy {
public:
    explicit PressurePolicy(double threshold = 10) : m_threshold(threshold) {}
    bool alarm(std::optional<double> someAvg10, qint64 nowMs);

private:
    double m_threshold;
    std::optional<qint64> m_lastAlarm;
};
std::optional<double> readMemoryPressure(const QString &root);
