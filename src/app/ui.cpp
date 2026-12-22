#include "ui.h"

#include <QFontDatabase>
#include <QGuiApplication>
#include <QIcon>
#include <QQuickStyle>

void setupUi(QGuiApplication &app)
{
    app.setApplicationName(QStringLiteral("victus-kontrol"));
    app.setApplicationDisplayName(QStringLiteral("Victus Kontrol"));
    app.setDesktopFileName(QStringLiteral("victus-kontrol"));
    app.setWindowIcon(QIcon(QStringLiteral(":/qt/qml/VictusKontrol/victus-kontrol.svg")));
    QQuickStyle::setStyle(QStringLiteral("Basic"));
    const int id = QFontDatabase::addApplicationFont(QStringLiteral(":/qt/qml/VictusKontrol/fonts/Saira.ttf"));
    QFont font = app.font();
    if (id >= 0)
        font.setFamily(QFontDatabase::applicationFontFamilies(id).first());
    font.setPixelSize(15);
    app.setFont(font);
}
