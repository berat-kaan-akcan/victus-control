#include "disks.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <memory>

void readDisks(QObject *owner, std::function<void(const QList<Disk> &)> then)
{
    using Interfaces = QMap<QString, QVariantMap>;
    static const QString service = "org.freedesktop.UDisks2", controller = service + ".NVMe.Controller";
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(QDBusMessage::createMethodCall(
        service, "/org/freedesktop/UDisks2", "org.freedesktop.DBus.ObjectManager", "GetManagedObjects")), owner);
    QObject::connect(w, &QDBusPendingCallWatcher::finished, owner, [owner, w, then = std::move(then)] {
        w->deleteLater();
        QMap<QDBusObjectPath, Interfaces> objects;
        if (!w->isError() && w->reply().signature() == "a{oa{sa{sv}}}")
            w->reply().arguments().at(0).value<QDBusArgument>() >> objects;
        objects.removeIf([](const auto &o) { return !o.value().contains(controller); });
        if (objects.isEmpty())
            return then({});
        // The answers may come in any order; the disks keep theirs.
        auto found = std::make_shared<QMap<QString, Disk>>();
        auto waiting = std::make_shared<qsizetype>(objects.size());
        for (auto o = objects.cbegin(); o != objects.cend(); ++o) {
            QDBusMessage call = QDBusMessage::createMethodCall(service, o.key().path(), controller, "SmartGetAttributes");
            call << QVariantMap();
            auto *answer = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(call), owner);
            QObject::connect(answer, &QDBusPendingCallWatcher::finished, owner,
                    [answer, then, found, waiting, path = o.key().path(), drive = o.value().value(service + ".Drive"), properties = o.value().value(controller)] {
                answer->deleteLater();
                const QDBusPendingReply<QVariantMap> reply = *answer;
                if (const auto h = reply.isError() ? std::nullopt : readSsdHealth(reply.value(), properties))
                    found->insert(path, {path.section('/', -1), drive["Model"].toString().replace('-', ' '),
                                         drive["Revision"].toString(), drive["Size"].toDouble(), *h});
                if (--*waiting == 0)
                    then(found->values());
            });
        }
    });
}
