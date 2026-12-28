/**
 * This file is part of Podcatcher for Sailfish OS.
 * Author: Johan Paul (johan.paul@gmail.com)
 *
 * Podcatcher for Sailfish OS is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Podcatcher for Sailfish OS is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Podcatcher for Sailfish OS.  If not, see <http://www.gnu.org/licenses/>.
 */
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QDir>
#include <QVariant>

#include <QtDebug>
#include <QThread>

#include "podcastglobals.h"
#include "podcastepisode.h"
#include "podcastmanager.h"

#include "episodedownload.h"

static constexpr int MaxEpisodeRedirects = 5;

PodcastEpisode::PodcastEpisode(QObject *parent) :
    QObject(parent)
{
    m_state = PodcastEpisode::GetState;
    m_bytesDownloaded = 0;
    m_lastPlayed = QDateTime();
    m_hasBeenCanceled = false;
    m_currentDownload = nullptr;
    m_playFilename = "";
    m_user = "";
    m_password = "";
    m_downloadFile = nullptr;
    m_new = false;
    m_finished = false;

    //m_saveOnSDCOnf = new MGConfItem("/apps/ControlPanel/Podcatcher/saveOnSDCard", this);

}

PodcastEpisode::~PodcastEpisode()
{
    qDebug() << "Destructing episode "<< this->m_title << " from " << (this->channel() ? this->channel()->title() : "unknown channel");
}

void PodcastEpisode::setTitle(const QString &title)
{
    m_title = title;
}

QString PodcastEpisode::title() const
{
    return m_title;
}

void PodcastEpisode::setDownloadLink(const QString &downloadLink)
{
    m_downloadLink = downloadLink;
}

QString PodcastEpisode::downloadLink() const
{
    if (m_downloadLink.isEmpty()) {
        qWarning() << "Download link for postcast is empty! Cannot download.";
    }
    return m_downloadLink;
}

static bool isShareableUrl(const QString &value)
{
    const QUrl url(value, QUrl::StrictMode);
    return url.isValid() && !url.host().isEmpty() && url.userInfo().isEmpty()
            && (url.scheme() == "https" || url.scheme() == "http");
}

void PodcastEpisode::setWebsiteUrl(const QString &url)
{
    const QString trimmed = url.trimmed();
    m_websiteUrl = isShareableUrl(trimmed) ? trimmed : QString();
}

QString PodcastEpisode::websiteUrl() const
{
    return m_websiteUrl;
}

QString PodcastEpisode::shareUrl() const
{
    if (!m_websiteUrl.isEmpty())
        return m_websiteUrl;
    return isShareableUrl(m_downloadLink) ? m_downloadLink : QString();
}

void PodcastEpisode::setDescription(const QString &desc)
{
    m_description = desc;
}

QString PodcastEpisode::description() const
{
    return m_description;
}

void PodcastEpisode::setPubTime(const QDateTime &pubDate)
{
    m_pubDateTime = pubDate;
}

QDateTime PodcastEpisode::pubTime() const
{
    return m_pubDateTime;
}

void PodcastEpisode::setDuration(const QString &duration)
{
    m_duration = duration;
}

QString PodcastEpisode::duration() const
{
    return m_duration;
}

void PodcastEpisode::setDownloadSize(qint64 downloadSize)
{
    m_downloadSize = downloadSize;
}

qint64 PodcastEpisode::downloadSize() const
{
    return m_downloadSize;
}

qint64 PodcastEpisode::alreadyDownloaded()
{
    return m_bytesDownloaded;
}

void PodcastEpisode::setDbId(int id)
{
    m_dbid = id;
}


int PodcastEpisode::dbid() const
{
    return m_dbid;
}

void PodcastEpisode::setState(PodcastEpisode::EpisodeStates newState)
{
    if (m_state != newState) {
        qDebug() << "Setting episode state to " << newState;
        m_state = newState;
        emit episodeChanged();
    }
}

QString PodcastEpisode::episodeState() const
{

    // Optimize: since downloading is asked several times during downloading, put it here first.
    if (m_state == DownloadingState) {
        return QString("downloading");
    }

    /*
    if(m_finished){
        return "finished";
    }
    */

    if (m_lastPlayed.isValid() && !m_finished && !m_playFilename.isEmpty()) {
        return "played";
    }

    if (!m_playFilename.isEmpty()) {
        return "downloaded";
    }

    if (!m_hasBeenCanceled) {
        if (m_downloadLink.isEmpty()) {
            return "undownloadable";
        }
    }

    switch(m_state) {
    case DownloadedState:
        return QString("downloaded");
    case QueuedState:
        return QString("queued");
    case GetState:
    case CanceledState:
    default:
        return QString("get");
    }
}

bool PodcastEpisode::finished() const
{
    return m_finished;
}

void PodcastEpisode::setPlayFilename(const QString &playFilename)
{
    if (playFilename != m_playFilename) {
        m_playFilename = playFilename;
        emit episodeChanged();
    }
}

QString PodcastEpisode::playFilename() const
{
    return m_playFilename;
}


void PodcastEpisode::setChannel(PodcastChannel* channel)
{
    m_channel = channel;
}


int PodcastEpisode::channelid() const
{
    if(m_channel)
        return m_channel->channelDbId();
    else {
        qWarning() << "Channel not set!";
        return -1;
    }
}

PodcastChannel *PodcastEpisode::channel()
{
    return m_channel;
}

void PodcastEpisode::downloadEpisode()
{
    m_downloadRedirects = 0;
    startDownloadRequest(QUrl(m_downloadLink));
}

void PodcastEpisode::startDownloadRequest(QUrl downloadUrl)
{
    qDebug() << "Downloading podcast:" << downloadUrl;
    qDebug() << "CurrentThread" << QThread::currentThread();
    qDebug() << "Episode Thread" << this->thread();
    if (m_dlNetworkManager == nullptr) {
        qWarning() << "No QNetworkAccessManager specified for this episode. Cannot proceed.";
        return;
    }

    qDebug() << "QNAM accessible: "<< m_dlNetworkManager->Accessible;

    if (!downloadUrl.isValid()) {
        qWarning() << "Provided podcast download URL is not valid.";
        return;
    }

    if(downloadUrl.userName().isEmpty() && !m_user.isEmpty()){
        downloadUrl.setUserName(m_user);
        downloadUrl.setPassword(m_password);
        qDebug()<< "Using credentials for " << m_user;
    }

    QNetworkRequest request;
    request.setUrl(downloadUrl);
    request.setRawHeader("User-Agent", "Podcatcher Podcast client");
    //request.setRawHeader( "Accept" , "*/*" );

    m_errorMessage.clear();
    const QString path = getDownloadDir();
    if (path.isEmpty()) {
        m_errorMessage = tr("SD card not available! Make sure SD card is mounted and decrypted!");
    } else if (!QDir().mkpath(path)) {
        m_errorMessage = tr("Cannot create download directory %1").arg(path);
    } else {
        m_downloadFile = new EpisodeDownload(QDir(path), downloadUrl.fileName(), this);
        if (!m_downloadFile->open(QIODevice::WriteOnly))
            m_errorMessage = m_downloadFile->errorString();
    }

    if (!m_errorMessage.isEmpty()) {
        delete m_downloadFile;
        m_downloadFile = nullptr;
        emit podcastEpisodeDownloadFailed(this);
        return;
    }

    m_currentDownload = m_dlNetworkManager->get(request);
    connect(m_currentDownload, SIGNAL(finished()),
            this, SLOT(onPodcastEpisodeDownloadCompleted()));
    connect(m_currentDownload, SIGNAL(downloadProgress(qint64,qint64)),
            this, SLOT(onDownloadProgress(qint64, qint64)));

    connect(m_currentDownload,SIGNAL(error(QNetworkReply::NetworkError)),
            this, SLOT(onDownloadError(QNetworkReply::NetworkError)));

    connect(m_currentDownload, SIGNAL(metaDataChanged()),
            this, SLOT(onMetaDataChanged()));

    connect(m_currentDownload, SIGNAL(readyRead()),
            this,SLOT(onDownloadReadyRead()));
}

void PodcastEpisode::onDownloadProgress(qint64 bytesReceived, qint64 bytesTotal)
{
    m_bytesDownloaded = bytesReceived;
    m_downloadSize = bytesTotal;
    //qDebug() << "Download Progress in" <<title() << bytesReceived;
    emit episodeChanged();
}

void PodcastEpisode::onDownloadReadyRead()
{
    if (!m_downloadFile->appendData(m_currentDownload->readAll())) {
        m_errorMessage = m_downloadFile->errorString();
        // abort() emits finished(), which handles cleanup and reports the error once.
        m_currentDownload->abort();
    }
}

void PodcastEpisode::onPodcastEpisodeDownloadCompleted()
{
    auto *reply = m_currentDownload;
    m_currentDownload = nullptr;
    reply->deleteLater();
    auto *file = m_downloadFile;
    m_downloadFile = nullptr;

    const QString redirectedUrl = PodcastManager::redirectedRequest(reply);
    if (m_errorMessage.isEmpty() && !redirectedUrl.isEmpty()) {
        if (m_downloadRedirects < MaxEpisodeRedirects) {
            ++m_downloadRedirects;
            delete file;
            startDownloadRequest(QUrl(redirectedUrl));
            return;
        }
        m_errorMessage = tr("Too many redirects while downloading the episode.");
    }

    if (m_errorMessage.isEmpty()) {
        const QString contentType = reply->header(QNetworkRequest::ContentTypeHeader)
                .toString().section(';', 0, 0).trimmed().toLower();
        if (reply->error() != QNetworkReply::NoError) {
            m_errorMessage = reply->errorString();
        } else if (contentType == "text/html" || contentType == "application/xhtml+xml") {
            m_errorMessage = tr("Server returned a web page instead of an audio file.");
        } else if (!file->appendData(reply->readAll()) || !file->finish()) {
            m_errorMessage = file->error() == QFileDevice::NoError
                    ? tr("Downloaded file is empty or incomplete.") : file->errorString();
        }
    }

    if (!m_errorMessage.isEmpty()) {
        delete file;
        emit podcastEpisodeDownloadFailed(this);
        return;
    }

    m_playFilename = file->fileName();
    delete file;
    emit podcastEpisodeDownloaded(this);
}

void PodcastEpisode::setDownloadManager(QNetworkAccessManager *qnam)
{
    m_dlNetworkManager = qnam;
}

void PodcastEpisode::setLastPlayed(const QDateTime &lastPlayed)
{
    if (lastPlayed != m_lastPlayed) {
        m_lastPlayed = lastPlayed;
        emit episodeChanged();
    }
}

QDateTime PodcastEpisode::lastPlayed() const
{
    return m_lastPlayed;
}

void PodcastEpisode::setHasBeenCanceled(bool canceled)
{
    if(canceled)
        m_state = PodcastEpisode::CanceledState;

    if (canceled != m_hasBeenCanceled) {
        m_hasBeenCanceled = canceled;
        emit episodeChanged();
    }

}

void PodcastEpisode::setCredentails(const QString &user, const QString &password)
{
    m_user = user;
    m_password = password;
}

bool PodcastEpisode::hasBeenCanceled() const
{
    return m_hasBeenCanceled;
}

void PodcastEpisode::cancelCurrentDownload()
{
    if (m_currentDownload != nullptr &&
            m_state == DownloadingState) {
        qDebug() << "Canceling current episode download request...";

        setHasBeenCanceled(true);

        m_currentDownload->disconnect(this);
        m_currentDownload->abort();
        m_currentDownload->deleteLater();
        m_currentDownload = nullptr;
        delete m_downloadFile;
        m_downloadFile = nullptr;
    }
}

void PodcastEpisode::deleteDownload()
{
    if (m_playFilename.isEmpty()) {
        setFinished(true);
        return;
    } else {
        qDebug() << "Deleting locally downloaded podcast:" << m_playFilename;
    }

    QFile download(m_playFilename);
    if (!download.remove()) {
        QFileInfo fi(download);
        qWarning() << "Unable to remove locally downloaded podcast:" << fi.canonicalFilePath();
    }

    cancelCurrentDownload();
    setPlayFilename("");
    //setLastPlayed(QDateTime());
    setFinished(true);
    setState(PodcastEpisode::GetState);
    setHasBeenCanceled(true);             // TODO: This will denote to the UI not to download it again automatically. Better method name would be good.
}

void PodcastEpisode::setAsPlayed()
{
    setLastPlayed(QDateTime::currentDateTime());
}

void PodcastEpisode::setAsUnplayed()
{
    setFinished(false);
    setLastPlayed(QDateTime());
    setState(EpisodeStates::DownloadedState);
}

void PodcastEpisode::setAsFinished()
{
    setFinished(true);
    //    setState(EpisodeStates::FinishedState);
}


void PodcastEpisode::setAsUnFinished()
{
    setFinished(false);
    //    setState(EpisodeStates::FinishedState);
}

void PodcastEpisode::setFinished(bool finished)
{
    if (!m_finished == finished){
        m_finished = finished;
        emit episodeChanged();
    }
}


void PodcastEpisode::setPlayPosition(int playPosition){
    if (m_playPosition != playPosition){
        m_playPosition = playPosition;
        emit playPositionChanged(playPosition);
    }
}

void PodcastEpisode::setNew(bool episodeNew)
{
    if (episodeNew != m_new){
        m_new = episodeNew;
        emit episodeChanged();
    }
}

int PodcastEpisode::playPosition() const{
    return m_playPosition;
}

bool PodcastEpisode::episodeNew() const
{
    return m_new;
}

/*bool PodcastEpisode::isOnlyWebsiteUrl() const
{
    return (!isValidAudiofile() && QUrl(m_downloadLink).isValid());
}
*/
void PodcastEpisode::getAudioUrl()
{
    m_streamResolverTries = 0;
    m_streamResolverManager = new QNetworkAccessManager(this);
    QNetworkRequest request;
    QUrl url = this->downloadLink();
    if(url.userName().isEmpty()){
        url.setUserName(m_user);
        url.setPassword(m_password);
    }
    request.setUrl(this->downloadLink());

    QNetworkReply *reply = m_streamResolverManager->get(request);
    connect(reply, SIGNAL(metaDataChanged()),
            this,  SLOT(onAudioUrlMetadataChanged()));

}

QString PodcastEpisode::errorMessage() const
{
    return m_errorMessage;
}

void PodcastEpisode::onAudioUrlMetadataChanged()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());

    if (isValidAudiofile(reply)) {
        emit streamingUrlResolved(reply->url().toString(), m_title);
        m_streamResolverManager->deleteLater();
    } else {
        QString redirectedUrl = PodcastManager::redirectedRequest(reply);

        if (m_streamResolverTries < MaxEpisodeRedirects && QUrl(redirectedUrl).isValid()) {
            qDebug() << "We have been redirected...";
            QNetworkRequest request;
            request.setUrl(redirectedUrl);

            QNetworkReply *newReply = m_streamResolverManager->get(request);
            connect(newReply, SIGNAL(metaDataChanged()),
                    this,  SLOT(onAudioUrlMetadataChanged()));

            m_streamResolverTries++;

        } else {
            qDebug() << "Error resolving streaming URL!";
            emit streamingUrlResolved("", "");
            m_streamResolverManager->deleteLater();
        }
    }

    reply->deleteLater();
}

void PodcastEpisode::onDownloadError(QNetworkReply::NetworkError err)
{
    qDebug() << "While downloading " << m_title << " occured " << err;
}

void PodcastEpisode::onMetaDataChanged()
{
    qDebug() << m_currentDownload->rawHeaderList();
}

bool PodcastEpisode::isValidAudiofile(QNetworkReply *reply) const
{
    QString contentType = reply->header(QNetworkRequest::ContentTypeHeader).toString();

    qDebug() << "Content-Type is "<<contentType;

    if (contentType == "audio/mpeg" ||
            contentType == "audio/mpeg3" ||
            contentType == "audio/ogg"   ||
            contentType == "audio/x-ogg"   ||
            contentType == "audio/aac"   ||
            contentType  == "audio/x-m4a" ||
            contentType == "audio/mp4") {
        qDebug() << "Found audio URL to stream: " << reply->url();
        return true;
    }

    qDebug() << "No audio file found:" << reply->url();

    return false;
}

QString PodcastEpisode::getDownloadDir()
{
//if(!m_saveOnSDCOnf->value().toBool())
    auto conf = MGConfItem("/apps/ControlPanel/Podcatcher/saveOnSDCard", this);

    if (!conf.value().toBool())
        return PODCATCHER_PODCAST_DLDIR;
    else {
        QString sd = getSDPath();
        if(sd.isEmpty()){ //no SD mounted
            //m_saveOnSDCOnf->set(false);
            qWarning() << "SD not mounted.";
            //return "!SD";
            return QString();
            //return PODCATCHER_PODCAST_DLDIR;
        }

       return sd+"/podcasts/";
    }
}

QString PodcastEpisode::getSDPath()
{
    QStringList paths;
    const QString username = qgetenv("USER");
    if (!username.isEmpty())
        paths << QString("/run/media/%1/").arg(username);
    paths <<  "/media/sdcard/";

    QString sd;

    foreach (const QString& path, paths) {

        QDir dir(path);
        if (dir.exists()){
            QStringList lst = dir.entryList(QDir::Dirs);

            foreach (const QString& s, lst) {
                if (s.startsWith("."))
                    continue;

                sd = QString("%1%2").arg(path).arg(s);
                return sd;
            }
        }
    }

    return sd;
}

