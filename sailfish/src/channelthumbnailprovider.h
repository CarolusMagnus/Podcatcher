#pragma once

#include <QQuickImageProvider>

class ChannelThumbnailProvider final : public QQuickImageProvider
{
public:
    ChannelThumbnailProvider();
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
    static void removeThumbnails(const QString &logoPath);
};
