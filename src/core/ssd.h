#pragma once
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <optional>

struct SsdProblem {
    enum Kind { ReadOnly, Degraded, Spare, Errors, Worn, Hot } kind;
    QString text; // what is wrong and what to do
};

// What an NVMe disk says about its own wear.
struct SsdHealth {
    int used = 0;                  // percent of the rated life; can pass 100
    std::optional<int> spare, spareLimit; // percent of the spare blocks left, and where it gets serious
    std::optional<int> temp, warnTemp;    // °C
    qint64 written = 0, read = 0;  // bytes
    qint64 hours = 0, starts = 0, unsafeShutdowns = 0, mediaErrors = 0, hotMinutes = 0;
    QStringList warnings;          // the disk's own alarms, in the words of UDisks

    int percent() const { return used >= 100 ? 0 : 100 - used; }
    // Hours of running until the rated life is used up at the pace so far. Empty while there is too little to tell.
    std::optional<qint64> hoursLeft() const;
    // What needs attention, the worst first.
    QList<SsdProblem> problems() const;
};
// From the answer to SmartGetAttributes and the properties of org.freedesktop.UDisks2.NVMe.Controller.
// Empty when the wear is not among them.
std::optional<SsdHealth> readSsdHealth(const QVariantMap &attributes, const QVariantMap &properties);
