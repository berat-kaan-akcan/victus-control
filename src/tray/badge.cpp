#include "badge.h"

#include <QFontDatabase>
#include <QPainter>
#include <QPainterPath>

namespace {

constexpr int kHot = 90;

QColor badgeColor(std::optional<int> temp, const QString &profile)
{
    // The same colours as Theme.qml.
    if (temp && *temp >= kHot)
        return QColor("#ffc857");
    return profile == "low-power" ? QColor("#5ed3b3") : profile == "performance" ? QColor("#ff8466") : QColor("#6ea8ff");
}

} // namespace

QPixmap badge(std::optional<int> temp, const QString &profile, int size)
{
    static const QString family = QFontDatabase::applicationFontFamilies(
        QFontDatabase::addApplicationFont(QStringLiteral(":/tray/Saira.ttf"))).value(0);
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(badgeColor(temp, profile));
    const double edge = size / 22.0;
    const QRectF plate = QRectF(pixmap.rect()).adjusted(0, edge, 0, -edge);
    p.drawRoundedRect(plate, size * 0.22, size * 0.22);

    // As large as fits, centred by the digits themselves and not by the font's line height.
    QFont font(family, -1, QFont::Bold);
    font.setPixelSize(size);
    QPainterPath text;
    text.addText(0, 0, font, temp ? QString::number(*temp) : QStringLiteral("–"));
    const QRectF box = text.boundingRect();
    const double scale = std::min(plate.width() * 0.84 / box.width(), plate.height() * 0.68 / box.height());
    p.translate(plate.center());
    p.scale(scale, scale);
    p.translate(-box.center());
    p.setBrush(QColor("#0f1629"));
    p.drawPath(text);
    return pixmap;
}

QIcon badgeIcon(std::optional<int> temp, const QString &profile)
{
    QIcon icon;
    for (int size : {22, 32, 44, 64})
        icon.addPixmap(badge(temp, profile, size));
    return icon;
}
