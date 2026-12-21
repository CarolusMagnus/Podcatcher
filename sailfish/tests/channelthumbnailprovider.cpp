#include "../src/channelthumbnailprovider.h"
#include <QDir>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <cassert>

// Run from the repository root with the application resources linked.
int main(int argc, char **argv)
{
    QTemporaryDir tmp;
    assert(tmp.isValid());
    qputenv("XDG_CONFIG_HOME", tmp.path().toUtf8() + "/config");
    qputenv("XDG_CACHE_HOME", tmp.path().toUtf8() + "/cache");
    QGuiApplication app(argc, argv);
    const QString config = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    assert(QDir().mkpath(config));
    const QString path = config + "/logo.png";
    const QString url = QUrl::fromLocalFile(path).toString();
    const QString cache = QStandardPaths::writableLocation(QStandardPaths::CacheLocation)
            + "/thumbnails/";
    const QString small = cache + "100x100/logo.png";
    const QString large = cache + "200x200/logo.png";
    ChannelThumbnailProvider provider;
    auto load = [&](int side) {
        return provider.requestImage(url, nullptr, QSize(side, side));
    };
    auto save = [&](int w, int h, Qt::GlobalColor color) {
        QImage image(w, h, QImage::Format_ARGB32);
        image.fill(color);
        assert(image.save(path));
    };

    assert(!load(100).isNull() && !QFile::exists(small));
    save(3000, 2000, Qt::red);
    assert(load(100).size() == QSize(100, 66));
    assert(load(200).size() == QSize(200, 133));
    assert(QImage(large).size() == QSize(200, 133));

    // A second provider must reuse the disk cache even without a Qt Quick cache.
    QImage marker(100, 66, QImage::Format_RGB32);
    marker.fill(Qt::green);
    assert(marker.save(small));
    ChannelThumbnailProvider second;
    assert(second.requestImage(url, nullptr, QSize(100, 100)).pixel(0, 0) == qRgb(0, 255, 0));
    QFile broken(small);
    assert(broken.open(QIODevice::WriteOnly));
    broken.close();
    assert(load(100).pixel(0, 0) == qRgb(255, 0, 0));
    assert(!QImage(small).isNull());

    save(2000, 3000, Qt::blue);
    provider.removeThumbnails(path);
    assert(!QFile::exists(small) && !QFile::exists(large));
    QQuickView view;
    view.engine()->addImageProvider("channelthumbnail", new ChannelThumbnailProvider);
    view.setSource(QUrl::fromLocalFile(QFileInfo("sailfish/qml/pages/PodcastChannelLogo.qml").absoluteFilePath()));
    auto item = view.rootObject();
    assert(item);
    item->setWidth(100);
    item->setHeight(100);
    item->setProperty("useThumbnail", true);
    item->setProperty("channelLogo", url);
    view.show();
    QElapsedTimer timer;
    timer.start();
    while (item->property("status").toInt() != 1 && timer.elapsed() < 5000)
        app.processEvents();
    assert(item->property("status").toInt() == 1);
    assert(QImage(small).size() == QSize(66, 100));
    assert(item->property("paintedWidth").toDouble() == 66);
    assert(item->property("horizontalAlignment").toInt() == Qt::AlignLeft);
    assert(item->property("verticalAlignment").toInt() == Qt::AlignVCenter);
    assert(item->property("asynchronous").toBool());
    assert(item->property("cache").toBool());
    item->setProperty("channelLogo", path);
    timer.restart();
    while (item->property("status").toInt() != 1 && timer.elapsed() < 5000)
        app.processEvents();
    assert(item->property("paintedWidth").toDouble() == 66);
    item->setProperty("channelLogo", url);
    item->setProperty("useThumbnail", false);
    assert(item->property("source").toUrl() == QUrl(url));
    assert(!item->property("asynchronous").toBool());
    assert(item->property("cache").toBool());

    QFile::remove(path);
    provider.removeThumbnails(path);
    assert(!QFile::exists(small));
    save(300, 300, Qt::red);
    assert(load(100).size() == QSize(100, 100));
    assert(QDir(cache).removeRecursively());
    QFile blocked(QDir::cleanPath(cache + "."));
    assert(blocked.open(QIODevice::WriteOnly));
    assert(load(100).pixel(0, 0) == qRgb(255, 0, 0));
}
