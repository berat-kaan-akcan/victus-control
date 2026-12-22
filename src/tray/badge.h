#pragma once
#include <QIcon>
#include <QString>
#include <optional>

// A rounded badge in the colour of the power mode with the temperature in it. Readable on any panel colour.
QPixmap badge(std::optional<int> temp, const QString &powerProfile, int size);
QIcon badgeIcon(std::optional<int> temp, const QString &powerProfile);
