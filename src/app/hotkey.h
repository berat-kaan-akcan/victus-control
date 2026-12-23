#pragma once
#include <QString>
#include <functional>
#include <optional>

class QObject;

// What the OMEN key does. KDE owns this: the choices are the actions in victus-kontrol.desktop, and the key is one of
// its global shortcuts, so System Settings shows and changes the same thing.
struct Hotkey {
    QString action; // _launch | power | fans, or empty when it does nothing of ours
    QString other;  // the other application that has the key
    bool operator==(const Hotkey &) const = default;
};
// `then` gets nothing when KDE's shortcut service does not answer.
void readHotkey(QObject *owner, std::function<void(std::optional<Hotkey>)> then);
// Gives the key to the action and takes it from whoever has it. Other keys of the actions stay.
// Returns an empty string or what went wrong.
QString writeHotkey(const QString &action);
