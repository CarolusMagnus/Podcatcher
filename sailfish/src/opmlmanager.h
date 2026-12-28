// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QAbstractListModel>
#include <QNetworkAccessManager>
#include <QQueue>
#include <QSet>
#include <QUrl>

class PodcastManager;

class OpmlManager : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY summaryChanged)
    Q_PROPERTY(int selectedCount READ selectedCount NOTIFY summaryChanged)
    Q_PROPERTY(int subscribedCount READ subscribedCount NOTIFY summaryChanged)
    Q_PROPERTY(int archivedCount READ archivedCount NOTIFY summaryChanged)
    Q_PROPERTY(int invalidCount READ invalidCount NOTIFY summaryChanged)
    Q_PROPERTY(int duplicateCount READ duplicateCount NOTIFY summaryChanged)
    Q_PROPERTY(bool importRunning READ importRunning NOTIFY progressChanged)
    Q_PROPERTY(int importTotal READ importTotal NOTIFY progressChanged)
    Q_PROPERTY(int importProcessed READ importProcessed NOTIFY progressChanged)
    Q_PROPERTY(int importSuccessful READ importSuccessful NOTIFY progressChanged)
    Q_PROPERTY(int importFailed READ importFailed NOTIFY progressChanged)
    Q_PROPERTY(int importSkipped READ importSkipped NOTIFY progressChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorChanged)

public:
    enum ImportState { Available, Subscribed, Archived, Importing, Imported, Skipped, Failed };
    Q_ENUM(ImportState)
    enum Role { TitleRole = Qt::UserRole + 1, FeedRole, LogoRole, SelectedRole,
                LoadingRole, StateRole, ErrorRole, IncludedRole };

    explicit OpmlManager(PodcastManager *manager, QObject *parent = nullptr);
    ~OpmlManager() override;
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE bool loadOpml(const QUrl &fileUrl);
    Q_INVOKABLE bool exportOpml();
    Q_INVOKABLE void setSelected(int row, bool selected);
    Q_INVOKABLE void selectAll();
    Q_INVOKABLE void deselectAll();
    Q_INVOKABLE void requestLogo(int row);
    Q_INVOKABLE void startImport();
    Q_INVOKABLE void clear();

    int count() const { return entries.size(); }
    int selectedCount() const { return selected; }
    int subscribedCount() const { return subscribed; }
    int archivedCount() const { return archived; }
    int invalidCount() const { return invalid; }
    int duplicateCount() const { return duplicates; }
    bool importRunning() const { return running; }
    int importTotal() const { return total; }
    int importProcessed() const { return successful + failed + skipped; }
    int importSuccessful() const { return successful; }
    int importFailed() const { return failed; }
    int importSkipped() const { return skipped; }
    QString errorMessage() const { return error; }

signals:
    void summaryChanged();
    void progressChanged();
    void errorChanged();
    void importFinished(int successful, int failed, int skipped);
    void exportFinished(const QString &filePath, int count);

private:
    struct Entry {
        QString title;
        QUrl feed, logo;
        ImportState state = Available;
        bool selected = true;
        bool includedInImport = false;
        bool loading = false;
        bool attempted = false;
        QString error;
        bool selectable() const { return state == Available || state == Failed; }
    };
    void selectRange(int first, int last, bool value);
    void cancelPreviews();
    void pumpPreviews();
    void fetchLogo(int row, const QUrl &url, int redirects);
    void pumpImport();
    void onSubscriptionFinished(const QUrl &url, bool success, const QString &message, const QUrl &localLogo);
    bool setError(const QString &message);

    PodcastManager *manager;
    QVector<Entry> entries;
    QNetworkAccessManager network;
    QSet<QNetworkReply *> previews;
    QQueue<int> previewQueue, pending;
    QHash<QUrl, int> active;
    int selected = 0, subscribed = 0, archived = 0, invalid = 0, duplicates = 0;
    int total = 0, successful = 0, failed = 0, skipped = 0;
    bool running = false;
    QString error;
};
