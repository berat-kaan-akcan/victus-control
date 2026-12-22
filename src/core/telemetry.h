#pragma once
#include <QByteArray>
#include <QElapsedTimer>
#include <QList>
#include <QString>
#include <optional>

struct Snapshot {
    std::optional<double> cpuTemp, cpuWatts, cpuUsage, nvmeTemp, batteryHealth;
    std::optional<double> batteryWatts, batteryWh, batteryFullWh, batteryDesignWh; // watts: in or out
    std::optional<int> fan1Rpm, fan2Rpm, batteryPercent, muxMode;
    std::optional<bool> plugged; // a charger (barrel or USB-C) is supplying power
    QString batteryName, batteryStatus, powerProfile, boardName;
    bool gpuAsleep = false;
};

struct GpuReading {
    std::optional<double> temp, watts;
    std::optional<int> util, mhz;
    std::optional<qint64> memUsed, memTotal;
};

// Reads sensors below `root` ("/" on a real machine). Never writes.
class Telemetry {
public:
    explicit Telemetry(QString root = QStringLiteral("/"));
    Snapshot read();
    // True only when an NVIDIA GPU is present and runtime-suspended.
    bool gpuAsleep() const;
    QString powerProfile() const;
    std::optional<bool> plugged() const;
    std::optional<double> cpuTemp() const;
    std::optional<int> batteryPercent() const;
    // One for each memory module, in the order of the slots. Not part of read(): it is asked over a slow bus.
    QList<double> ramTemps() const;
    // Present and in use or idling, not asleep or on its way there.
    bool gpuAwake() const;
    // A screen is connected to a port of the NVIDIA GPU, so it cannot sleep.
    bool gpuHasScreen() const;

private:
    QString nvidiaDevice() const;
    QString m_root;
    std::optional<quint64> m_lastEnergy;
    QElapsedTimer m_energyClock;
    quint64 m_cpuBusy = 0, m_cpuTotal = 0;
};

// Expects: temperature.gpu,power.draw,utilization.gpu,clocks.gr,memory.used,memory.total
GpuReading parseNvidiaSmi(const QByteArray &csv);
// How long to wait before asking nvidia-smi again; asking too often keeps an idle GPU awake.
int gpuPollIntervalMs(const GpuReading &last, int idleMs = 30000);
std::optional<double> wattsFromEnergy(quint64 prevUj, quint64 nowUj, quint64 maxUj, double seconds);
