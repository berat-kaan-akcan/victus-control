#pragma once
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

// A throwaway directory that stands in for "/" so tests never touch real hardware.
class FakeRoot {
public:
    QString path() const { return m_dir.path(); }
    void write(const QString &rel, const QByteArray &data) {
        const QString full = m_dir.filePath(rel);
        QDir().mkpath(QFileInfo(full).path());
        QFile f(full);
        QVERIFY2(f.open(QIODevice::WriteOnly), qPrintable(full));
        f.write(data);
    }

private:
    QTemporaryDir m_dir;
};
