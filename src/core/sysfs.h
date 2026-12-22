#pragma once
#include <QByteArray>
#include <QFile>
#include <QString>

inline QByteArray slurp(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll().trimmed() : QByteArray();
}

inline bool spit(const QString &path, const QByteArray &value)
{
    // Never create files: a missing attribute must be an error.
    QFile f(path);
    return f.open(QIODevice::WriteOnly | QIODevice::ExistingOnly | QIODevice::Unbuffered) && f.write(value) > 0;
}

inline bool spit(const QString &path, int value) { return spit(path, QByteArray::number(value)); }
