#pragma once

#include <QDir>
#include <QRegularExpression>
#include <QSaveFile>
#include <QMutex>
#include <QSet>

class EpisodeDownload : public QSaveFile
{
public:
    EpisodeDownload(const QDir &directory, const QString &sourceName, QObject *parent)
        : QSaveFile(reservePath(directory, sourceName), parent) {}

    ~EpisodeDownload() override
    {
        Reservations &active = reservations();
        QMutexLocker lock(&active.mutex);
        active.paths.remove(fileName().toCaseFolded());
    }

    bool appendData(const QByteArray &data)
    {
        return data.isEmpty() || write(data) == data.size();
    }

    bool finish()
    {
        const qint64 bytes = pos();
        return bytes > 0 && commit() && QFileInfo(fileName()).size() == bytes;
    }

private:
    // QSaveFile only publishes the destination at commit time.
    struct Reservations {
        QMutex mutex;
        QSet<QString> paths;
    };

    static Reservations &reservations()
    {
        static Reservations active;
        return active;
    }

    static QString reservePath(const QDir &directory, QString name)
    {
        name.remove(QRegularExpression(R"([\\/:*?"<>|\x00-\x1f])"));
        name.remove(QRegularExpression("[. ]+$"));
        if (name.isEmpty())
            name = "episode";

        const int dot = name.lastIndexOf('.');
        const QString base = dot > 0 ? name.left(dot) : name;
        const QString extension = dot > 0 ? name.mid(dot) : QString();
        Reservations &active = reservations();
        QMutexLocker lock(&active.mutex);
        QString path = directory.absoluteFilePath(name);
        // Removable media may treat names differing only in case as identical.
        for (int i = 1; active.paths.contains(path.toCaseFolded()) || QFileInfo::exists(path); ++i)
            path = directory.absoluteFilePath(base + "_" + QString::number(i) + extension);
        active.paths.insert(path.toCaseFolded());
        return path;
    }
};
