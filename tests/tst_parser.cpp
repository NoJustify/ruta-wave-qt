#include "../src/parser.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QTest>

// Expectations follow the original Swift test suite; the fixtures are the same files.
class ParserTest : public QObject {
    Q_OBJECT

    static QJsonValue fixture(const char *name)
    {
        QFile file(QStringLiteral(FIXTURES "/%1.json").arg(QLatin1String(name)));
        if (!file.open(QIODevice::ReadOnly))
            qFatal("missing fixture %s", name);
        return QJsonDocument::fromJson(file.readAll()).object();
    }
    static QJsonValue damaged(const QJsonValue &value, QRandomGenerator &random)
    {
        if (random.bounded(400) == 0) {
            const QJsonValue wrong[] = {QJsonValue(), QJsonValue(7), QJsonValue("x"), QJsonArray(), QJsonObject(), QJsonArray{QJsonValue()}};
            return wrong[random.bounded(6)];
        }
        if (value.isObject()) {
            QJsonObject out;
            const QJsonObject in = value.toObject();
            for (auto it = in.begin(); it != in.end(); ++it)
                out.insert(it.key(), damaged(it.value(), random));
            return out;
        }
        if (value.isArray()) {
            QJsonArray out;
            for (const QJsonValue &entry : value.toArray())
                out.append(damaged(entry, random));
            return out;
        }
        return value;
    }
    static QVariantMap ok(const Parser::Result &result)
    {
        if (!result.error.isEmpty())
            QTest::qFail(qPrintable(QStringLiteral("parser error ") + result.error), __FILE__, __LINE__);
        return result.data;
    }
    static QStringList column(const QVariant &items, const char *key)
    {
        QStringList out;
        for (const QVariant &item : items.toList())
            out.append(item.toMap().value(QLatin1String(key)).toString());
        return out;
    }

private slots:
    void album()
    {
        const QVariantMap page = ok(Parser::album(fixture("album")));
        const QVariantMap header = page["header"].toMap();
        QCOMPARE(header["title"].toString(), "OK Computer");
        QCOMPARE(header["subtitle"].toString(), QStringLiteral("Album • 1997"));
        QCOMPARE(header["secondSubtitle"].toString(), QStringLiteral("12 songs • 53 minutes"));
        QCOMPARE(column(header["artists"], "browseId"), QStringList{"UCr_iyUANcn9OX_yy9piYoLw"});
        QVERIFY(page["playlistId"].toString().startsWith("OLAK5uy_"));
        QCOMPARE(header["shuffle"].toMap()["playlistId"], header["play"].toMap()["playlistId"]);
        QVERIFY(!header["shuffle"].toMap()["params"].toString().isEmpty());
        QVERIFY(header["radio"].toMap()["playlistId"].toString().startsWith("RDAMPL"));
        QCOMPARE(column(page["items"], "title"), (QStringList{"Airbag", "Paranoid Android", "Subterranean Homesick Alien"}));
        QCOMPARE(column(page["items"], "number"), (QStringList{"1", "2", "3"}));
        QCOMPARE(column(page["items"], "duration").first(), "4:48");
        QCOMPARE(column(page["items"], "videoId").first(), "jNY_wLukVW0");
        QCOMPARE(column(page["items"], "isVideo"), (QStringList{"false", "true", "false"}));
        QCOMPARE(page["shelves"].toList().size(), 2);
    }

    void pagesParse_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<QString>("op");
        for (const char *name : {"home", "home-signed-in", "home-continuation", "explore", "mood-category", "moods-and-genres", "more-albums", "new-releases", "related", "charts", "artist-albums"})
            QTest::newRow(name) << QString(name) << "shelves";
        for (const char *name : {"artist", "artist-podcast-channel", "podcast-channel"})
            QTest::newRow(name) << QString(name) << "artist";
        for (const char *name : {"playlist", "playlist-own", "playlist-top-songs", "liked-music"})
            QTest::newRow(name) << QString(name) << "playlist";
        for (const char *name : {"library-albums", "library-artists", "library-playlists", "library-songs", "library-subscriptions", "library-podcasts", "library-reload"})
            QTest::newRow(name) << QString(name) << "library";
        for (const char *name : {"search", "search-songs", "search-podcasts", "search-episodes", "search-correction", "search-podcast-show"})
            QTest::newRow(name) << QString(name) << "search";
    }
    void pagesParse()
    {
        QFETCH(QString, name);
        QFETCH(QString, op);
        const QJsonValue json = fixture(qPrintable(name));
        const Parser::Result result = op == "shelves" ? (name == "charts" ? Parser::charts(json) : Parser::browse(json))
            : op == "artist" ? Parser::artist(json) : op == "playlist" ? Parser::playlist(json)
            : op == "library" ? Parser::library(json) : Parser::search(json);
        const QVariantMap page = ok(result);
        const QVariantList rows = page[op == "shelves" || op == "artist" ? "shelves" : "items"].toList();
        QVERIFY(!rows.isEmpty());
        for (const QVariant &row : rows) {
            const QVariantMap map = row.toMap();
            for (const QVariant &item : map.contains("items") ? map["items"].toList() : QVariantList{row}) {
                QVERIFY(!item.toMap()["title"].toString().isEmpty());
                QVERIFY(!item.toMap()["kind"].toString().isEmpty());
            }
        }
    }

    void continuations()
    {
        QVERIFY(!ok(Parser::playlistMore(fixture("playlist-continuation")))["items"].toList().isEmpty());
        QVERIFY(!ok(Parser::libraryMore(fixture("library-continuation")))["items"].toList().isEmpty());
        QVERIFY(!ok(Parser::search(fixture("search-songs-continuation")))["items"].toList().isEmpty());
        QVERIFY(!ok(Parser::podcastMore(fixture("podcast-continuation")))["items"].toList().isEmpty());
        QVERIFY(!ok(Parser::watchNext(fixture("next-continuation")))["items"].toList().isEmpty());
        QVERIFY(!ok(Parser::laterMore(fixture("episodes-for-later-continuation")))["items"].toList().isEmpty());
        QVERIFY(!ok(Parser::channelsMore(fixture("library-podcast-channels-continuation")))["items"].toList().isEmpty());
        QVERIFY(!ok(Parser::browse(fixture("home")))["more"].toString().isEmpty());
        QVERIFY(!ok(Parser::playlist(fixture("playlist")))["more"].toString().isEmpty());
    }

    void missingPages()
    {
        QCOMPARE(Parser::playlist(fixture("playlist-missing")).error, "notAvailable");
        QCOMPARE(Parser::podcast(fixture("podcast-missing")).error, "notAvailable");
        QCOMPARE(Parser::lyrics(fixture("lyrics-none")).error, "notAvailable");
        QCOMPARE(Parser::timedLyrics(fixture("timed-lyrics-none")).error, "notAvailable");
        QCOMPARE(Parser::timedLyrics(fixture("timed-lyrics-untimed")).error, "notAvailable");
        QCOMPARE(Parser::browse(QJsonObject()).error, "badResponse");
    }

    void ownPlaylist()
    {
        const QVariantMap own = ok(Parser::playlist(fixture("playlist-own")));
        QVERIFY(own["owned"].toBool());
        QVERIFY(!own["items"].toList().first().toMap()["setVideoId"].toString().isEmpty());
        QVERIFY(!ok(Parser::playlist(fixture("playlist")))["owned"].toBool());
    }

    void account()
    {
        QVERIFY(!ok(Parser::guide(fixture("guide")))["items"].toList().isEmpty());
        QVERIFY(ok(Parser::guide(fixture("guide-guest")))["items"].toList().isEmpty());
        const QVariantList days = ok(Parser::history(fixture("history")))["days"].toList();
        QVERIFY(!days.isEmpty());
        QVERIFY(!days.first().toMap()["items"].toList().first().toMap()["feedbackToken"].toString().isEmpty());
        QVERIFY(ok(Parser::history(fixture("history-guest")))["days"].toList().isEmpty());
        QVERIFY(!ok(Parser::channels(fixture("library-podcast-channels")))["items"].toList().isEmpty());
        QVERIFY(!ok(Parser::later(fixture("episodes-for-later")))["items"].toList().isEmpty());
        QVERIFY(!ok(Parser::podcast(fixture("podcast")))["items"].toList().isEmpty());
        QVERIFY(!ok(Parser::podcast(fixture("podcast-saved")))["playlistId"].toString().isEmpty());
    }

    void watchNext()
    {
        const QVariantMap radio = ok(Parser::watchNext(fixture("next-radio")));
        QVERIFY(radio["items"].toList().size() > 1);
        QVERIFY(!radio["chips"].toList().isEmpty());
        QVERIFY(!radio["lyricsId"].toString().isEmpty());
        QVERIFY(!radio["relatedId"].toString().isEmpty());
        QVERIFY(ok(Parser::watchNext(fixture("next-no-lyrics")))["lyricsId"].toString().isEmpty());
        QVERIFY(!ok(Parser::watchNext(fixture("next-counterpart")))["items"].toList().isEmpty());
    }

    void lyrics()
    {
        QVERIFY(!ok(Parser::lyrics(fixture("lyrics")))["text"].toString().isEmpty());
        const QVariantList lines = ok(Parser::timedLyrics(fixture("timed-lyrics")))["lines"].toList();
        QVERIFY(lines.size() > 1);
        double last = -1;
        for (const QVariant &line : lines) {
            const double start = line.toMap()["start"].toDouble();
            QVERIFY(start >= last);
            last = start;
        }
    }

    void searchDetails()
    {
        QVERIFY(!ok(Parser::search(fixture("search")))["top"].toMap().isEmpty());
        QVERIFY(!ok(Parser::search(fixture("search")))["chips"].toList().isEmpty());
        QVERIFY(!ok(Parser::search(fixture("search-correction")))["correction"].toMap().isEmpty());
        QVERIFY(ok(Parser::search(fixture("search-empty")))["items"].toList().isEmpty());
        QVERIFY(!ok(Parser::suggestions(fixture("suggestions")))["queries"].toList().isEmpty());
        QVERIFY(!ok(Parser::suggestions(fixture("suggestions-history")))["recent"].toList().isEmpty());
    }

    void charts()
    {
        const QVariantMap page = ok(Parser::charts(fixture("charts")));
        QVERIFY(page["countries"].toList().size() > 1);
        QVERIFY(!page["country"].toString().isEmpty());
    }

    // The answers are not under our control: whatever is missing or of another type, the parser must not crash.
    void damagedPages()
    {
        using Parse = Parser::Result (*)(const QJsonValue &);
        const std::pair<const char *, Parse> pages[] = {{"home", Parser::browse}, {"album", Parser::album}, {"artist", Parser::artist}, {"playlist", Parser::playlist},
            {"podcast", Parser::podcast}, {"library-songs", Parser::library}, {"search", Parser::search}, {"suggestions", Parser::suggestions}, {"next-radio", Parser::watchNext},
            {"timed-lyrics", Parser::timedLyrics}, {"lyrics", Parser::lyrics}, {"charts", Parser::charts}, {"history", Parser::history}, {"guide", Parser::guide}};
        QRandomGenerator random(1);
        for (const auto &[name, parse] : pages) {
            const QJsonValue whole = fixture(name);
            for (int round = 0; round < 60; ++round)
                parse(damaged(whole, random));
        }
    }

    void helpers()
    {
        QCOMPARE(Parser::parseDuration("4:48"), 288);
        QCOMPARE(Parser::parseDuration("1:02:03"), 3723);
        QCOMPARE(Parser::parseDuration("26M plays"), -1);
        QCOMPARE(Parser::cleanupTitle("Numb (Official Video)"), "Numb");
        QCOMPARE(Parser::cleanupTitle("Radiohead - Topic"), "Radiohead");
    }
};

QTEST_GUILESS_MAIN(ParserTest)
#include "tst_parser.moc"
