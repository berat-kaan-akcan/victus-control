#include "hotkey.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusReply>

// The types of KDE's shortcut service: a key sequence is (ai), a way to compare is (i).
struct KeySequence {
    QList<int> keys;
};
struct MatchType {
    int type = 0; // equal
};
struct ShortcutInfo {
    QString action, actionName, component, componentName;
};
Q_DECLARE_METATYPE(KeySequence)
Q_DECLARE_METATYPE(MatchType)
Q_DECLARE_METATYPE(ShortcutInfo)

static QDBusArgument &operator<<(QDBusArgument &a, const KeySequence &k) { a.beginStructure(); a << k.keys; a.endStructure(); return a; }
static const QDBusArgument &operator>>(const QDBusArgument &a, KeySequence &k) { a.beginStructure(); a >> k.keys; a.endStructure(); return a; }
static QDBusArgument &operator<<(QDBusArgument &a, const MatchType &m) { a.beginStructure(); a << m.type; a.endStructure(); return a; }
static const QDBusArgument &operator>>(const QDBusArgument &a, MatchType &m) { a.beginStructure(); a >> m.type; a.endStructure(); return a; }
static QDBusArgument &operator<<(QDBusArgument &a, const ShortcutInfo &s)
{
    a.beginStructure();
    a << s.action << s.actionName << s.component << s.componentName << QString() << QString() << QList<int>() << QList<int>();
    a.endStructure();
    return a;
}
static const QDBusArgument &operator>>(const QDBusArgument &a, ShortcutInfo &s)
{
    QString context, contextName;
    QList<int> keys, defaults;
    a.beginStructure();
    a >> s.action >> s.actionName >> s.component >> s.componentName >> context >> contextName >> keys >> defaults;
    a.endStructure();
    return a;
}

namespace {

constexpr int kKey = Qt::Key_Launch2; // KEY_PROG2 of the "HP WMI hotkeys" device
constexpr int kTimeoutMs = 2000;
const QString kApp = QStringLiteral("victus-kontrol.desktop");
const QList<std::pair<QString, QString>> kActions{{"_launch", "Victus Kontrol"}, {"power", "Güç modunu değiştir"}, {"fans", "Fanları tam hıza al veya geri döndür"}};

QDBusMessage call(const QString &method)
{
    static const bool registered = [] {
        qDBusRegisterMetaType<KeySequence>();
        qDBusRegisterMetaType<QList<KeySequence>>();
        qDBusRegisterMetaType<MatchType>();
        qDBusRegisterMetaType<ShortcutInfo>();
        qDBusRegisterMetaType<QList<ShortcutInfo>>();
        return true;
    }();
    Q_UNUSED(registered)
    QDBusMessage m = QDBusMessage::createMethodCall("org.kde.kglobalaccel", "/kglobalaccel", "org.kde.KGlobalAccel", method);
    m.setAutoStartService(false); // other desktops do without
    return m;
}

QDBusMessage whoHasTheKey()
{
    return call("globalShortcutsByKey") << QVariant::fromValue(KeySequence{{kKey, 0, 0, 0}}) << QVariant::fromValue(MatchType{});
}

QString setKeys(const QStringList &id, const QList<KeySequence> &keys)
{
    const QDBusMessage answer = QDBusConnection::sessionBus().call(
        call("setForeignShortcutKeys") << id << QVariant::fromValue(keys), QDBus::Block, kTimeoutMs);
    return answer.type() == QDBusMessage::ErrorMessage ? answer.errorMessage() : QString();
}

// Adds the key to an action or takes it away.
QString change(const QStringList &id, bool has)
{
    const QDBusReply<QList<KeySequence>> reply = QDBusConnection::sessionBus().call(call("shortcutKeys") << id, QDBus::Block, kTimeoutMs);
    if (!reply.isValid())
        return reply.error().message();
    QList<KeySequence> keys = reply.value();
    const auto ours = [](const KeySequence &k) { return k.keys.value(0) == kKey && k.keys.value(1) == 0; };
    const auto before = keys.size();
    keys.removeIf([&](const KeySequence &k) { return k.keys.value(0) == 0 || ours(k); });
    if (has)
        keys.append({{kKey, 0, 0, 0}});
    else if (keys.size() == before)
        return {};
    return setKeys(id, keys);
}

} // namespace

void readHotkey(QObject *owner, std::function<void(std::optional<Hotkey>)> then)
{
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(whoHasTheKey()), owner);
    QObject::connect(w, &QDBusPendingCallWatcher::finished, owner, [w, then = std::move(then)] {
        const QDBusPendingReply<QList<ShortcutInfo>> reply = *w;
        w->deleteLater();
        if (reply.isError())
            return then(std::nullopt);
        Hotkey h;
        for (const ShortcutInfo &s : reply.value())
            (s.component == kApp ? h.action : h.other) = s.component == kApp ? s.action : s.componentName;
        then(h);
    });
}

QString writeHotkey(const QString &action)
{
    const QDBusReply<QList<ShortcutInfo>> holders = QDBusConnection::sessionBus().call(whoHasTheKey(), QDBus::Block, kTimeoutMs);
    if (!holders.isValid())
        return holders.error().message();
    // KDE gives a key to one action only, so take it away first.
    for (const ShortcutInfo &s : holders.value()) {
        if (s.component == kApp ? s.action == action : action.isEmpty())
            continue;
        if (const QString problem = change({s.component, s.action, s.componentName, s.actionName}, false); !problem.isEmpty())
            return problem;
    }
    for (const auto &[name, title] : kActions) {
        if (name != action)
            continue;
        const QStringList id{kApp, name, "Victus Kontrol", title};
        QDBusConnection::sessionBus().call(call("doRegister") << id, QDBus::Block, kTimeoutMs); // KDE may not have read our menu entry yet
        return change(id, true);
    }
    return {};
}
