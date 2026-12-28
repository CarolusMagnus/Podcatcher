// SPDX-License-Identifier: GPL-2.0-or-later
#include "opmlmanager.h"
#include "podcastmanager.h"
#include "podcastrssparser2.h"

#include <QDate>
#include <QDir>
#include <QNetworkReply>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

namespace {
constexpr int concurrency = 3;

struct Feed {
    QString title;
    QUrl url;
};

bool webUrl(const QUrl &url)
{
    return url.isValid() && !url.host().isEmpty()
            && (url.scheme() == "https" || url.scheme() == "http");
}

bool readFeeds(QIODevice *device, QVector<Feed> &feeds, int &invalid, int &duplicates)
{
    QXmlStreamReader xml(device);
    QSet<QUrl> seen;
    bool body = false;
    int depth = 0;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isDTD())
            return false;
        if (xml.isEndElement())
            --depth;
        if (!xml.isStartElement())
            continue;
        if (depth == 0) {
            if (xml.name() != "opml")
                return false;
        } else if (depth == 1) {
            if (xml.name() != "body") {
                xml.skipCurrentElement();
                continue;
            }
            body = true;
        } else {
            if (xml.name() != "outline") {
                xml.skipCurrentElement();
                continue;
            }
            const auto attrs = xml.attributes();
            if (attrs.hasAttribute("xmlUrl")) {
                const QUrl url(attrs.value("xmlUrl").toString().trimmed(), QUrl::StrictMode);
                if (!webUrl(url)) {
                    ++invalid;
                } else if (seen.contains(url)) {
                    ++duplicates;
                } else {
                    seen.insert(url);
                    QString title = attrs.value("title").toString().trimmed();
                    if (title.isEmpty())
                        title = attrs.value("text").toString().trimmed();
                    feeds.append(Feed{title.isEmpty() ? url.toString() : title, url});
                }
            } else if (attrs.value("type").toString().toLower() == "rss") {
                ++invalid;
            }
        }
        ++depth;
    }
    return body && !xml.hasError();
}

bool writeFeeds(QIODevice *device, const QVector<Feed> &feeds)
{
    QXmlStreamWriter xml(device);
    xml.setAutoFormatting(true);
    xml.writeStartDocument();
    xml.writeStartElement("opml");
    xml.writeAttribute("version", "2.0");
    xml.writeStartElement("head");
    xml.writeTextElement("title", "Podcatcher Subscriptions");
    xml.writeEndElement();
    xml.writeStartElement("body");
    for (const Feed &feed : feeds) {
        xml.writeEmptyElement("outline");
        xml.writeAttribute("type", "rss");
        xml.writeAttribute("text", feed.title);
        xml.writeAttribute("title", feed.title);
        xml.writeAttribute("xmlUrl", feed.url.toString(QUrl::FullyEncoded));
    }
    xml.writeEndElement();
    xml.writeEndElement();
    xml.writeEndDocument();
    return !xml.hasError();
}
} // namespace

OpmlManager::OpmlManager(PodcastManager *manager, QObject *parent)
    : QAbstractListModel(parent), manager(manager)
{
    connect(manager, &PodcastManager::subscriptionFinished,
            this, &OpmlManager::onSubscriptionFinished);
}

OpmlManager::~OpmlManager()
{
    cancelPreviews();
}

int OpmlManager::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : count();
}

QHash<int, QByteArray> OpmlManager::roleNames() const
{
    return {{TitleRole, "title"}, {FeedRole, "feedUrl"}, {LogoRole, "logoUrl"},
            {IncludedRole, "includedInImport"}, {SelectedRole, "selected"}, {LoadingRole, "logoLoading"},
            {StateRole, "importState"}, {ErrorRole, "errorMessage"}};
}

QVariant OpmlManager::data(const QModelIndex &idx, int role) const
{
    if (!idx.isValid() || idx.row() >= count())
        return {};
    const Entry &entry = entries.at(idx.row());
    switch (role) {
    case TitleRole: return entry.title;
    case FeedRole: return entry.feed;
    case LogoRole: return entry.logo;
    case IncludedRole: return entry.includedInImport;
    case SelectedRole: return entry.selected;
    case LoadingRole: return entry.loading;
    case StateRole: return int(entry.state);
    case ErrorRole: return entry.error;
    default: return {};
    }
}

bool OpmlManager::setError(const QString &message)
{
    error = message;
    emit errorChanged();
    return error.isEmpty();
}

void OpmlManager::clear()
{
    cancelPreviews();
    if (running)
        return;
    beginResetModel();
    entries.clear();
    selected = subscribed = archived = invalid = duplicates = 0;
    total = successful = failed = skipped = 0;
    endResetModel();
    setError({});
    emit summaryChanged();
    emit progressChanged();
}

bool OpmlManager::loadOpml(const QUrl &fileUrl)
{
    if (running)
        return setError(tr("Import in progress."));
    clear();
    if (!fileUrl.isLocalFile() && !fileUrl.scheme().isEmpty())
        return setError(tr("Select a local OPML file."));
    QFile file(fileUrl.isLocalFile() ? fileUrl.toLocalFile() : fileUrl.path());
    if (!file.open(QIODevice::ReadOnly))
        return setError(file.errorString());

    QVector<Feed> feeds;
    int bad = 0, repeated = 0;
    if (!readFeeds(&file, feeds, bad, repeated))
        return setError(tr("Invalid OPML file."));

    QHash<QUrl, PodcastChannel *> existing;
    for (auto *channel : manager->podcastChannelArchiveModel()->channels())
        existing.insert(QUrl(channel->url()), channel);
    for (auto *channel : manager->podcastChannelsModel()->channels())
        existing.insert(QUrl(channel->url()), channel);

    beginResetModel();
    invalid = bad;
    duplicates = repeated;
    for (const Feed &feed : feeds) {
        Entry entry;
        entry.feed = feed.url;
        entry.title = feed.title;
        if (auto *channel = existing.value(feed.url)) {
            entry.logo = QUrl(channel->logo());
            entry.selected = false;
            entry.state = channel->archived() ? Archived : Subscribed;
            if (entry.state == Archived)
                ++archived;
            else
                ++subscribed;
        } else {
            ++selected;
        }
        entries.append(entry);
    }
    endResetModel();
    emit summaryChanged();
    return !feeds.isEmpty() || setError(tr("No valid podcast feeds found."));
}

bool OpmlManager::exportOpml()
{
    const QString path = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (path.isEmpty() || !QDir().mkpath(path))
        return setError(tr("Cannot access the Documents folder."));
    const QDir dir(path);
    const QString base = "Podcatcher-" + QDate::currentDate().toString(Qt::ISODate);
    QString name = dir.filePath(base + ".opml");
    for (int i = 1; QFile::exists(name); ++i)
        name = dir.filePath(base + "-" + QString::number(i) + ".opml");

    QVector<Feed> feeds;
    for (auto *channel : manager->podcastChannelsModel()->channels())
        feeds.append(Feed{channel->title(), QUrl(channel->url())});
    QSaveFile file(name);
    if (!file.open(QIODevice::WriteOnly) || !writeFeeds(&file, feeds) || !file.commit())
        return setError(file.errorString());
    setError({});
    emit exportFinished(name, feeds.size());
    return true;
}

void OpmlManager::setSelected(int row, bool value)
{
    selectRange(row, row, value);
}

void OpmlManager::selectAll()
{
    selectRange(0, count() - 1, true);
}

void OpmlManager::deselectAll()
{
    selectRange(0, count() - 1, false);
}

void OpmlManager::selectRange(int first, int last, bool value)
{
    if (running || first < 0 || last >= count() || last < first)
        return;
    for (int row = first; row <= last; ++row) {
        Entry &entry = entries[row];
        if (entry.selectable() && entry.selected != value) {
            entry.selected = value;
            selected += value ? 1 : -1;
        }
    }
    emit dataChanged(index(first), index(last), {SelectedRole});
    emit summaryChanged();
}

void OpmlManager::requestLogo(int row)
{
    if (running || row < 0 || row >= count())
        return;
    Entry &entry = entries[row];
    if (entry.attempted || !entry.selectable() || !entry.logo.isEmpty())
        return;
    entry.loading = entry.attempted = true;
    previewQueue.enqueue(row);
    emit dataChanged(index(row), index(row), {LoadingRole});
    pumpPreviews();
}

void OpmlManager::cancelPreviews()
{
    previewQueue.clear();
    for (auto *reply : previews) {
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
    }
    previews.clear();
    for (Entry &entry : entries) {
        if (entry.loading)
            entry.loading = entry.attempted = false;
    }
}

void OpmlManager::pumpPreviews()
{
    while (!previewQueue.isEmpty() && previews.size() < concurrency) {
        const int row = previewQueue.dequeue();
        fetchLogo(row, entries.at(row).feed, 0);
    }
}

void OpmlManager::fetchLogo(int row, const QUrl &url, int redirects)
{
    QNetworkRequest request(url);
    request.setRawHeader("User-Agent", "Podcatcher Sailfish Podcast client");
    auto *reply = network.get(request);
    previews.insert(reply);
    QTimer::singleShot(15000, reply, [reply]() {
        if (reply->isRunning())
            reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, row, redirects]() {
        previews.remove(reply);
        reply->deleteLater();
        Entry &entry = entries[row];
        if (reply->error() == QNetworkReply::NoError) {
            const QUrl target(PodcastManager::redirectedRequest(reply));
            if (!target.isEmpty()) {
                if (redirects < 10 && webUrl(target)) {
                    fetchLogo(row, target, redirects + 1);
                    return;
                }
            } else {
                PodcastChannel channel;
                channel.setUrl(reply->url().toString());
                if (PodcastRSSParser2::populateChannelFromChannelXML(&channel, reply->readAll())
                        && !channel.logoUrl().isEmpty()) {
                    const QUrl logo = reply->url().resolved(QUrl(channel.logoUrl()));
                    if (webUrl(logo))
                        entry.logo = logo;
                }
            }
        }
        entry.loading = false;
        emit dataChanged(index(row), index(row), {LoadingRole, LogoRole});
        pumpPreviews();
    });
}

void OpmlManager::startImport()
{
    if (running || !selected)
        return;
    running = true;
    cancelPreviews();
    total = selected;
    successful = failed = skipped = 0;
    for (int row = 0; row < count(); ++row) {
        entries[row].includedInImport = entries.at(row).selected;
        if (entries.at(row).includedInImport)
            pending.enqueue(row);
    }
    setError({});
    emit dataChanged(index(0), index(count() - 1), {LoadingRole, IncludedRole});
    emit progressChanged();
    pumpImport();
}

void OpmlManager::pumpImport()
{
    while (running && active.size() < concurrency && !pending.isEmpty()) {
        const int row = pending.dequeue();
        Entry &entry = entries[row];
        entry.state = Importing;
        entry.error.clear();
        // Duplicates can finish synchronously inside requestPodcastChannel().
        active.insert(entry.feed, row);
        emit dataChanged(index(row), index(row), {StateRole, ErrorRole});
        manager->requestPodcastChannel(entry.feed);
    }
    if (running && pending.isEmpty() && active.isEmpty()) {
        running = false;
        emit progressChanged();
        emit importFinished(successful, failed, skipped);
    }
}

void OpmlManager::onSubscriptionFinished(const QUrl &url, bool success, const QString &message, const QUrl &localLogo)
{
    if (!active.contains(url))
        return;
    const int row = active.take(url);
    Entry &entry = entries[row];
    entry.selected = false;
    --selected;
    entry.error = message;
    if (success) {
        if (localLogo.isLocalFile())
            entry.logo = localLogo;
        entry.state = Imported;
        ++successful;
    } else if (message.isEmpty()) {
        entry.state = Skipped;
        ++skipped;
    } else {
        entry.state = Failed;
        ++failed;
    }
    emit dataChanged(index(row), index(row), {SelectedRole, StateRole, ErrorRole, LogoRole});
    emit summaryChanged();
    emit progressChanged();
    QTimer::singleShot(0, this, &OpmlManager::pumpImport);
}
