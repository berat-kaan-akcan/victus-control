#include "intelapps.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <algorithm>

namespace {

const QByteArray kMark = "VICTUS_KONTROL=intel";
const QByteArray kChosen = "X-VictusKontrol-Intel=";      // the application it was chosen for
const QByteArray kCopy = "X-VictusKontrol-Copy=";         // hash of the system's entry this is a copy of
const QByteArray kActivated = "X-VictusKontrol-DBus=true"; // was started over D-Bus, which would bypass our Exec
constexpr qint64 kLargest = 1 << 20;

bool validId(const QString &id)
{
    return !id.isEmpty() && !id.startsWith(u'.') && !id.contains(u'/')
        && std::none_of(id.cbegin(), id.cend(), [](QChar c) { return c.category() == QChar::Other_Control; });
}

QByteArray content(const QString &path)
{
    if (!QFileInfo(path).isFile())
        return {};
    QFile f(path);
    return f.open(QIODevice::ReadOnly) && f.size() <= kLargest ? f.readAll() : QByteArray();
}

QByteArray hash(const QByteArray &text)
{
    return QCryptographicHash::hash(text, QCryptographicHash::Sha1).toHex();
}

// A line of the main group, without the key.
QByteArray value(const QByteArray &text, const QByteArray &key)
{
    bool inEntry = false;
    for (const QByteArray &line : text.split('\n')) {
        if (line.startsWith('['))
            inEntry = line.trimmed() == "[Desktop Entry]";
        else if (inEntry && line.startsWith(key))
            return line.mid(key.size()).trimmed();
    }
    return {};
}

QByteArray undone(const QByteArray &text)
{
    static const QRegularExpression ours(
        "^Exec=env VICTUS_KONTROL=intel(?: (?:__EGL_VENDOR_LIBRARY_FILENAMES|__GLX_VENDOR_LIBRARY_NAME|VK_DRIVER_FILES)=\\S+)* ");
    const bool activated = text.contains('\n' + kActivated + '\n');
    QByteArrayList out;
    for (const QByteArray &line : text.split('\n')) {
        if (line.startsWith(kChosen) || line.startsWith(kCopy) || line == kActivated)
            continue;
        if (activated && line == "DBusActivatable=false") {
            out += "DBusActivatable=true";
        } else if (line.startsWith("Exec=env ")) {
            const auto m = ours.match(QString::fromLatin1(line)); // Latin-1 keeps every byte in its place
            out += m.hasMatch() ? "Exec=" + line.mid(m.capturedLength()) : line;
        } else {
            out += line;
        }
    }
    return out.join('\n');
}

QByteArray changed(const QByteArray &text, const QString &id, const QByteArray &prefix, const QByteArray &copyOf)
{
    QByteArrayList out;
    const bool activated = value(text, "DBusActivatable=") == "true";
    bool marked = false;
    for (const QByteArray &line : text.split('\n')) {
        if (line.startsWith("Exec="))
            out += "Exec=" + prefix + line.mid(5);
        else if (activated && line.startsWith("DBusActivatable="))
            out += "DBusActivatable=false";
        else
            out += line;
        if (!marked && line.trimmed() == "[Desktop Entry]") {
            marked = true;
            out += kChosen + id.toUtf8();
            if (!copyOf.isEmpty())
                out += kCopy + copyOf;
            if (activated)
                out += kActivated;
        }
    }
    return out.join('\n');
}

bool save(const QString &path, const QByteArray &text)
{
    QSaveFile f(path); // keeps the permissions of a file that is there already
    return f.open(QIODevice::WriteOnly) && f.write(text) == text.size() && f.commit();
}

// Follows a small start script ("exec /opt/browser/browser ...") to the program it starts.
QString behindScript(const QString &path)
{
    static const QRegularExpression exec("^exec (/[^\\s\"'$;<>&|]+)", QRegularExpression::MultilineOption);
    const QByteArray text = QFileInfo(path).size() < 16384 ? content(path) : QByteArray();
    if (!text.startsWith("#!"))
        return path;
    const QString next = QFileInfo(exec.match(QString::fromUtf8(text)).captured(1)).canonicalFilePath();
    return next.isEmpty() ? path : next;
}

// The program and its fixed arguments: "/usr/bin/browser --new %U" and "browser" start the same one.
QStringList command(const QByteArray &text)
{
    QStringList parts = QProcess::splitCommand(QString::fromUtf8(value(undone(text), "Exec=")));
    static const QRegularExpression assignment("^\\w+=");
    if (!parts.isEmpty() && parts.first() == "env") {
        parts.removeFirst();
        while (!parts.isEmpty() && assignment.match(parts.first()).hasMatch())
            parts.removeFirst();
    }
    const auto end = std::find_if(parts.begin(), parts.end(), [](auto &p) { return p.startsWith(u'-') || p.startsWith(u'%'); });
    parts.erase(end, parts.end());
    if (parts.isEmpty())
        return {};
    const QString found = QStandardPaths::findExecutable(parts.first());
    if (!found.isEmpty())
        parts.first() = behindScript(QFileInfo(found).canonicalFilePath());
    // "sh -c ..." says nothing about the program.
    static const QSet<QString> starters{"sh", "bash", "dash", "zsh", "python", "python3", "java", "wine", "electron", "xdg-open", "flatpak", "snap"};
    const QString name = QFileInfo(parts.first()).fileName();
    const bool vague = std::any_of(starters.begin(), starters.end(), [&](auto &s) { return name == s || (s.size() > 3 && name.startsWith(s)); });
    return vague && parts.size() == 1 ? QStringList() : parts;
}

QStringList entries(const QString &dir)
{
    return QDir(dir).entryList({"*.desktop"}, QDir::Files);
}

QString undo(const QString &path)
{
    const QByteArray text = content(path), before = undone(text), copy = value(text, kCopy);
    // An untouched copy is not needed any more. If somebody edited it since, their changes stay.
    const bool done = !copy.isEmpty() && hash(before) == copy ? QFile::remove(path) : save(path, before);
    return done ? QString() : QStringLiteral("could not write ") + path;
}

} // namespace

QByteArray IntelApps::prefix() const
{
    if (!QFileInfo::exists(m_places.egl))
        return {};
    QByteArray out = "env " + kMark + " __EGL_VENDOR_LIBRARY_FILENAMES=" + QFile::encodeName(m_places.egl) + " __GLX_VENDOR_LIBRARY_NAME=mesa ";
    QStringList drivers;
    for (const QString &name : QDir(m_places.vulkan).entryList({"intel*.json"}, QDir::Files))
        drivers += m_places.vulkan + '/' + name;
    if (!drivers.isEmpty())
        out += "VK_DRIVER_FILES=" + QFile::encodeName(drivers.join(u':')) + ' ';
    return out;
}

bool IntelApps::startedBefore(const QList<QByteArray> &environments)
{
    bool without = false;
    for (const QByteArray &e : environments) {
        if (e.split('\0').contains(kMark))
            return false;
        without |= e.contains('=');
    }
    return without;
}

QString IntelApps::find(const QString &id) const
{
    if (validId(id))
        for (const QString &dir : m_places.own.mid(0, 1) + m_places.system)
            if (const QString path = dir + '/' + id + ".desktop"; QFileInfo(path).isFile())
                return path;
    return {};
}

bool IntelApps::offered(const QString &id) const
{
    const QByteArray exec = value(content(find(id)), "Exec=");
    return !exec.isEmpty() && !exec.contains("flatpak ") && !exec.startsWith("snap ");
}

QList<IntelApp> IntelApps::chosen() const
{
    QList<IntelApp> out;
    for (const QString &dir : m_places.own) {
        for (const QString &file : entries(dir)) {
            const QString id = QString::fromUtf8(value(content(dir + '/' + file), kChosen));
            if (id.isEmpty() || std::any_of(out.cbegin(), out.cend(), [&](auto &a) { return a.id == id; }))
                continue;
            const QString name = QString::fromUtf8(value(content(find(id)), "Name="));
            out.append({id, name.isEmpty() ? id : name});
        }
    }
    std::sort(out.begin(), out.end(), [](auto &a, auto &b) { return a.name.localeAwareCompare(b.name) < 0; });
    return out;
}

QString IntelApps::choose(const QString &id, bool on) const
{
    QString problem;
    if (!on) {
        for (const QString &dir : m_places.own)
            for (const QString &file : entries(dir))
                if (value(content(dir + '/' + file), kChosen) == id.toUtf8())
                    if (const QString p = undo(dir + '/' + file); !p.isEmpty())
                        problem = p;
        return problem;
    }
    if (!offered(id))
        return QStringLiteral("application not found");
    const QByteArray start = prefix();
    if (start.isEmpty())
        return QStringLiteral("no Intel driver found");
    const QStringList program = command(content(find(id)));
    const auto same = [&](const QString &file, const QByteArray &text) {
        return !text.isEmpty() && (file == id + ".desktop" || (!program.isEmpty() && command(text) == program));
    };
    for (const QString &dir : m_places.own) {
        for (const QString &file : entries(dir)) {
            const QByteArray text = content(dir + '/' + file);
            if (problem.isEmpty() && same(file, text) && value(text, kChosen).isEmpty() && !save(dir + '/' + file, changed(text, id, start, {})))
                problem = QStringLiteral("could not write ") + dir + '/' + file;
        }
    }
    const QString target = m_places.own.value(0);
    QDir().mkpath(target);
    for (const QString &dir : m_places.system) {
        for (const QString &file : entries(dir)) {
            const QByteArray text = content(dir + '/' + file);
            if (problem.isEmpty() && same(file, text) && !QFileInfo::exists(target + '/' + file)
                && !save(target + '/' + file, changed(text, id, start, hash(text))))
                problem = QStringLiteral("could not write ") + target + '/' + file;
        }
    }
    if (!problem.isEmpty())
        choose(id, false); // all or nothing
    return problem;
}

void IntelApps::refresh() const
{
    const QString dir = m_places.own.value(0);
    for (const QString &file : entries(dir)) {
        const QByteArray text = content(dir + '/' + file), copy = value(text, kCopy);
        if (copy.isEmpty() || hash(undone(text)) != copy)
            continue; // not a copy, or somebody changed it: leave it alone
        QByteArray now;
        for (const QString &system : m_places.system)
            if (now.isEmpty())
                now = content(system + '/' + file);
        if (now.isEmpty())
            QFile::remove(dir + '/' + file);
        else if (hash(now) != copy && !prefix().isEmpty())
            save(dir + '/' + file, changed(now, QString::fromUtf8(value(text, kChosen)), prefix(), hash(now)));
    }
}
