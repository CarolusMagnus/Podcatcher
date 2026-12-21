#include "channelthumbnailprovider.h"

#include <QDateTime>
#include <QDir>
#include <QImage>
#include <QMutex>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>

namespace {
// Keep decoding and scaling outside the lock. Never publish an image from
// before a replacement or deletion, even on filesystems with coarse timestamps.
QMutex cacheMutex;
quint64 generation = 0;

QString cacheRoot()
{
    const QString path = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    return path.isEmpty() ? QString() : path + "/thumbnails";
}

QString cacheName(const QFileInfo &logo)
{
    return logo.suffix() == "png" ? logo.fileName() : logo.fileName() + ".png";
}

QImage thumbnail(const QFileInfo &logo, const QSize &bounds)
{
    quint64 started;
    {
        QMutexLocker lock(&cacheMutex);
        started = generation;
    }
    if (!logo.isFile() || logo.isSymLink() || bounds.isEmpty())
        return {};

    const QString root = cacheRoot();
    const QString dir = root + QString("/%1x%2").arg(bounds.width()).arg(bounds.height());
    const QString path = dir + "/" + cacheName(logo);

    if (!root.isEmpty() && QFileInfo(path).lastModified() >= logo.lastModified()) {
        QImage cached(path);
        if (!cached.isNull() && cached.size().scaled(bounds, Qt::KeepAspectRatio) == cached.size())
            return cached;
    }

    QImage original(logo.filePath());
    if (original.isNull())
        return {};
    QImage result = original.scaled(bounds, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    if (!root.isEmpty() && !result.isNull() && QDir().mkpath(dir)) {
        QSaveFile file(path);
        if (file.open(QIODevice::WriteOnly) && result.save(&file, "PNG")) {
            QMutexLocker lock(&cacheMutex);
            if (started == generation)
                file.commit();
        }
    }
    return result;
}
}

ChannelThumbnailProvider::ChannelThumbnailProvider()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
}

QImage ChannelThumbnailProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    const QUrl url = QDir::isAbsolutePath(id) ? QUrl::fromLocalFile(id) : QUrl(id);
    const QFileInfo logo(url.toLocalFile());
    QImage image;
    if (url.isLocalFile() && logo.absolutePath() ==
            QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation))
        image = thumbnail(logo, requestedSize);
    if (image.isNull())
        image = QImage(":/gfx/Podcatcher_generic_podcast_cover.png")
                    .scaled(requestedSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    if (size)
        *size = image.size();
    return image;
}

void ChannelThumbnailProvider::removeThumbnails(const QString &logoPath)
{
    const QString root = cacheRoot();
    if (root.isEmpty() || logoPath.isEmpty())
        return;
    QMutexLocker lock(&cacheMutex);
    ++generation;
    const QDir cache(root);
    const QString name = cacheName(QFileInfo(logoPath));
    for (const QString &dir : cache.entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks))
        QFile::remove(cache.filePath(dir + "/" + name));
}
