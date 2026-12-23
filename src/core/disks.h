#pragma once
#include "ssd.h"
#include <functional>

class QObject;

struct Disk {
    QString id; // stays the same across restarts
    QString model, firmware;
    double size = 0; // bytes
    SsdHealth health;
};
// Asks UDisks for the NVMe disks, always in the same order. `then` gets an empty list when there is no answer.
void readDisks(QObject *owner, std::function<void(const QList<Disk> &)> then);
