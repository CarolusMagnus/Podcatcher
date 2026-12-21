#include "../src/episodedownload.h"
#include <QTemporaryDir>
#include <cassert>

int main()
{
    QTemporaryDir tmp;
    assert(tmp.isValid());
    QDir dir(tmp.path());
    {
        EpisodeDownload original(dir, "Folge 42 – Grüße.mp3", nullptr);
        assert(original.fileName() == dir.filePath("Folge 42 – Grüße.mp3"));
        EpisodeDownload cleaned(dir, R"(Mein/\:*?"<>|.Podcast.42.m4a)", nullptr);
        assert(cleaned.fileName() == dir.filePath("Mein.Podcast.42.m4a"));
        EpisodeDownload duplicate(dir, "Mein.Podcast.42.m4a", nullptr);
        assert(duplicate.fileName() == dir.filePath("Mein.Podcast.42_1.m4a"));
        EpisodeDownload missing(dir, "../", nullptr), another(dir, "", nullptr);
        assert(missing.fileName() == dir.filePath("episode"));
        assert(another.fileName() == dir.filePath("episode_1"));
    }
    QFile old(dir.filePath("1.mp3"));
    assert(old.open(QIODevice::WriteOnly));
    assert(old.write("old") == 3);
    old.close();

    EpisodeDownload first(dir, "1.mp3", nullptr), second(dir, "1.mp3", nullptr);
    assert(first.open(QIODevice::WriteOnly));
    assert(second.open(QIODevice::WriteOnly));
    assert(first.appendData("one") && second.appendData("two"));
    assert(second.finish() && first.finish());
    assert(first.fileName() == dir.filePath("1_1.mp3"));
    assert(second.fileName() == dir.filePath("1_2.mp3"));
    auto read = [](const QString &path) {
        QFile file(path);
        assert(file.open(QIODevice::ReadOnly));
        return file.readAll();
    };
    assert(read(old.fileName()) == "old");
    assert(read(first.fileName()) == "one");
    assert(read(second.fileName()) == "two");

    {
        EpisodeDownload empty(dir, "", nullptr), canceled(dir, "1.mp3", nullptr);
        assert(empty.open(QIODevice::WriteOnly) && !empty.finish());
        assert(canceled.fileName() == dir.filePath("1_3.mp3"));
        assert(canceled.open(QIODevice::WriteOnly) && canceled.appendData("partial"));
    }
    assert(dir.entryList(QDir::Files | QDir::Hidden).size() == 3);
    EpisodeDownload retry(dir, "1.mp3", nullptr);
    assert(retry.fileName() == dir.filePath("1_3.mp3"));
    EpisodeDownload unavailable(QDir(old.fileName()), "1.mp3", nullptr);
    assert(!unavailable.open(QIODevice::WriteOnly));
}
