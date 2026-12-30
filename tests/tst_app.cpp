#include "../src/app.h"
#include "../src/browsersignin.h"
#include "../src/innertube.h"
#include "../src/player.h"
#include "../src/session.h"
#include "../src/settings.h"

#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QSettings>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QWebEnginePage>
#include <QWebEngineProfile>

// The player's own state, links and settings. No test waits for the network.
class AppTest : public QObject {
    Q_OBJECT

    struct Objects {
        Settings settings{nullptr};
        Session session;
        InnerTube api{&session};
        Player player{&session, &api};
        App app{&settings, &session, &api, &player};
    };
    static void saveLast(double position)
    {
        QSettings().setValue("player/last", QVariantMap{{"videoId", "dQw4w9WgXcQ"}, {"playlistId", "PLx"}, {"position", position}, {"title", "Song"}, {"artist", "Artist"}, {"duration", 200.0}});
    }

private slots:
    void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
    void init()
    {
        QSettings settings;
        settings.clear();
        settings.setValue("app/language", "en");
    }

    void browserCookies()
    {
        const auto cookies = BrowserSignIn::parseCookies({
            QJsonObject{{"name", "SAPISID"}, {"value", "a/b"}, {"domain", ".youtube.com"}, {"path", "/"}, {"expires", 4102444800.5}, {"secure", true}, {"httpOnly", false}},
            QJsonObject{{"name", "__Host-GAPS"}, {"value", "1"}, {"domain", "accounts.google.com"}, {"path", "/"}, {"expires", -1}, {"secure", true}, {"httpOnly", true}, {"sameSite", "Lax"}},
            QJsonObject{{"name", "x"}, {"value", "1"}, {"domain", ".notyoutube.com"}, {"path", "/"}},
            QJsonObject{{"name", "x"}, {"value", "1"}, {"domain", "youtube.com.example.org"}, {"path", "/"}},
        });
        QCOMPARE(cookies.size(), 2);
        QCOMPARE(cookies[0].value(), "a/b");
        QCOMPARE(cookies[0].domain(), ".youtube.com");
        QCOMPARE(cookies[0].expirationDate().toSecsSinceEpoch(), 4102444800);
        QVERIFY(cookies[0].isSecure() && !cookies[0].isHttpOnly());
        QVERIFY(cookies[1].isSessionCookie() && cookies[1].isHttpOnly());
        QCOMPARE(cookies[1].sameSitePolicy(), QNetworkCookie::SameSite::Lax);
    }
    void visitIsSeenInTheNetworkLog()
    {
        const auto json = [](QByteArray text) { return text.replace('\'', '"') + '\n'; };
        const auto page = [&json](const QByteArray &id, const QByteArray &url) {
            return json("{'params':{'method':'GET','request_type':'main frame','url':'" + url + "'},'source':{'id':" + id + ",'type':1}},");
        };
        const auto answer = [&json](const QByteArray &id, const QByteArray &status) {
            return json("{'params':{'headers':['HTTP/1.1 " + status + "','server: ESF']},'source':{'id':" + id + ",'type':1}},");
        };
        const char *music = "https://music.youtube.com/", *google = "https://accounts.google.com/ServiceLogin?continue=https://music.youtube.com/";
        VisitLog log;
        QVERIFY(!log.feed(page("5", google) + answer("5", "200"))); // Google's page names the address too
        const QByteArray preconnect = page("6", music).replace("main frame", "preconnect");
        QVERIFY(!log.feed(preconnect + answer("6", "200")));
        QVERIFY(!log.feed(page("7", music) + answer("7", "302") + page("7", google) + answer("7", "200"))); // sent back to sign in
        QVERIFY(!log.feed(page("8", music) + answer("80", "200")));
        const QByteArray last = page("9", "https://music.youtube.com/?cbrd=1") + answer("9", "200");
        QVERIFY(!log.feed(last.left(last.size() - 20))); // the line is not complete yet
        QVERIFY(log.feed(last.right(20)));
    }
    void signInWindowStaysOpen()
    {
        const QByteArray google = "\x01https://accounts.google.com/v3/signin/identifier?continue=https://music.youtube.com/&service=youtube";
        QVERIFY(!BrowserSignIn::hasReachedMusic({}));
        QVERIFY(!BrowserSignIn::hasReachedMusic(google));
        QVERIFY(BrowserSignIn::hasReachedMusic(google + "\x01https://music.youtube.com/YouTube Music"));
    }
    void sessionSurvivesRestart()
    {
        const QString path = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/web/session";
        QDir().mkpath(QFileInfo(path).path());
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("SAPISID=abc; secure; expires=Fri, 01-Jan-2100 00:00:00 GMT; domain=.youtube.com; path=/\n"
                   "SID=google; secure; expires=Fri, 01-Jan-2100 00:00:00 GMT; domain=.google.com; path=/\n");
        file.close();
        {
            Session session;
            QVERIFY(QSignalSpy(&session, &Session::ready).wait(1000));
            QVERIFY(session.isSignedIn());
            QCOMPARE(session.cookieHeader(), "SAPISID=abc");
            session.signOut();
            QVERIFY(!session.isSignedIn());
        }
        Session session;
        QVERIFY(QSignalSpy(&session, &Session::ready).wait(1000));
        QVERIFY(!session.isSignedIn());
        QVERIFY(session.cookieHeader().isEmpty());
    }
    void nothingToRate()
    {
        Objects o;
        QVERIFY(!o.player.rate("LIKE")); // no song: the caller sends the rating itself
        saveLast(42);
        o.player.resumeLast();
        QSignalSpy notices(&o.player, &Player::notice);
        QVERIFY(o.player.rate("LIKE")); // a guest is asked to sign in
        QCOMPARE(notices.size(), 1);
    }
    // A page that plays `videoId`; its messages come from the test.
    static void report(Player &player, const QString &videoId)
    {
        player.findChild<QWebEnginePage *>("playerPage")->triggerAction(QWebEnginePage::Stop); // the real one stays silent
        PageBridge page(&player, nullptr);
        page.postMessage("test", R"({"type":"ready"})");
        page.postMessage("test", QString(R"({"type":"song","videoDetails":{"videoId":"%1","title":"T","author":"A","lengthSeconds":"200"}})").arg(videoId));
    }
    void ratingsStayWithTheirSongs()
    {
        Objects o;
        o.player.playTarget({{"videoId", "aaaaaaaaaaa"}});
        report(o.player, "aaaaaaaaaaa");
        o.player.setRating("aaaaaaaaaaa", "LIKE");
        QCOMPARE(o.player.like(), "LIKE");
        o.player.setRating("bbbbbbbbbbb", "DISLIKE"); // from a list, not the current song
        QCOMPARE(o.player.like(), "LIKE");
        report(o.player, "ccccccccccc");
        QCOMPARE(o.player.like(), "INDIFFERENT");
        report(o.player, "bbbbbbbbbbb");
        QCOMPARE(o.player.like(), "DISLIKE");
        report(o.player, "aaaaaaaaaaa"); // chosen a second time
        QCOMPARE(o.player.like(), "LIKE");
        QCOMPARE(o.player.ratingOf("ccccccccccc"), "");
    }
    // The old queue is gone with the pick, not when the page has the new one.
    void pickReplacesTheQueue()
    {
        Objects o;
        const auto ids = [&o] {
            QStringList out;
            for (const QVariant &row : o.player.queue())
                out.append(row.toMap()["videoId"].toString());
            return out;
        };
        const auto track = [](const QString &id) { return QVariantMap{{"kind", "track"}, {"videoId", id}, {"title", "T"}, {"subtitle", "A • Album"}, {"artists", QVariantList{QVariantMap{{"name", "A"}}}}}; };
        PageBridge page(&o.player, nullptr);
        o.player.playItem(track("aaaaaaaaaaa"));
        QCOMPARE(ids(), QStringList{"aaaaaaaaaaa"});
        QCOMPARE(o.player.queueIndex(), 0);
        QCOMPARE(o.player.artist(), "A");
        QVERIFY(o.player.details().isEmpty());
        QVERIFY(o.player.isQueueLoading());
        report(o.player, "aaaaaaaaaaa");
        page.postMessage("test", R"({"type":"queue","offset":0,"items":[]})");
        QCOMPARE(ids(), QStringList{"aaaaaaaaaaa"});
        page.postMessage("test", R"({"type":"queue","offset":0,"items":[{"videoId":"aaaaaaaaaaa","selected":true}]})");
        QVERIFY(o.player.isQueueLoading()); // the page adds the rest a moment later
        page.postMessage("test", R"({"type":"queue","offset":0,"items":[{"videoId":"aaaaaaaaaaa","selected":true},{"videoId":"bbbbbbbbbbb"}]})");
        QVERIFY(!o.player.isQueueLoading());
        QCOMPARE(ids().size(), 2);
        o.player.playItem(track("ccccccccccc"));
        QCOMPARE(ids(), QStringList{"ccccccccccc"});
        QVERIFY(o.player.isQueueLoading());
        page.postMessage("test", R"({"type":"queue","offset":0,"items":[{"videoId":"aaaaaaaaaaa"},{"videoId":"bbbbbbbbbbb"}]})"); // from the page that is leaving
        QCOMPARE(ids(), QStringList{"ccccccccccc"});
    }
    void unavailablePickGivesTheSongBack()
    {
        Objects o;
        o.player.playTarget({{"videoId", "aaaaaaaaaaa"}});
        report(o.player, "aaaaaaaaaaa");
        PageBridge page(&o.player, nullptr);
        page.postMessage("test", R"({"type":"queue","offset":0,"items":[{"videoId":"aaaaaaaaaaa","selected":true},{"videoId":"bbbbbbbbbbb"}]})");
        o.player.playTarget({{"videoId", "ccccccccccc"}}, {{"title", "Gone"}});
        QCOMPARE(o.player.queue().size(), 1);
        page.postMessage("next", R"({"type":"error"})");
        QTRY_COMPARE_WITH_TIMEOUT(o.player.queue().size(), 2, 5000);
        QVERIFY(!o.player.isQueueLoading());
        QCOMPARE(o.player.videoId(), "aaaaaaaaaaa");
        QVERIFY(o.player.isPaused());
    }
    // A page that ignores play is opened again where it was.
    void playIsRetried()
    {
        Objects o;
        o.player.playTarget({{"videoId", "aaaaaaaaaaa"}});
        report(o.player, "aaaaaaaaaaa");
        PageBridge page(&o.player, nullptr);
        page.postMessage("test", R"({"type":"playback","paused":false,"time":30})");
        page.postMessage("test", R"({"type":"playback","paused":true,"time":31})");
        QVERIFY(!o.player.isLoading());
        o.player.play();
        QTRY_VERIFY_WITH_TIMEOUT(o.player.isLoading(), 8000);
        QVERIFY(!o.player.isReady());
        QCOMPARE(o.player.position(), 31.0);
    }
    void sessionSurvivesPageLoads()
    {
        const QString base = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/web";
        QDir(base).removeRecursively();
        QDir().mkpath(base);
        QFile file(base + "/session");
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("SAPISID=abc; secure; expires=Fri, 01-Jan-2100 00:00:00 GMT; domain=.youtube.com; path=/\n"
                   "SID=def; HttpOnly; expires=Fri, 01-Jan-2100 00:00:00 GMT; domain=.google.com; path=/\n");
        file.close();
        // The engine opens its store with the first page; from the second run on it already holds these cookies.
        for (int run = 0; run < 3; ++run) {
            Session session;
            QVERIFY(QSignalSpy(&session, &Session::ready).wait(1000));
            QVERIFY2(session.isSignedIn(), qPrintable(QStringLiteral("run %1").arg(run)));
            QWebEnginePage page(session.profile());
            QSignalSpy loaded(&page, &QWebEnginePage::loadFinished);
            page.load(QUrl("about:blank"));
            QVERIFY(loaded.wait(10000));
            QTest::qWait(1500);
            QVERIFY2(session.isSignedIn(), qPrintable(QStringLiteral("after the page, run %1").arg(run)));
        }
    }
    // The site's player may move to its second video element; pause and play must still be reported.
    void bridgeFollowsTheVideoInUse()
    {
        QFile bridge(":/js/bridge.js");
        QVERIFY(bridge.open(QIODevice::ReadOnly));
        QWebEnginePage page;
        QSignalSpy loaded(&page, &QWebEnginePage::loadFinished);
        page.setHtml("<ytmusic-app></ytmusic-app><div id=movie_player><video id=a></video><video id=b></video></div>");
        QVERIFY(loaded.wait(10000));
        const auto evaluate = [&page](const QString &code) {
            QVariant result;
            bool done = false;
            page.runJavaScript(code, [&](const QVariant &value) {
                result = value;
                done = true;
            });
            [&] { QTRY_VERIFY(done); }();
            return result;
        };
        evaluate("window.sent = []; (() => { const post = (message) => sent.push(message);\n" + QString::fromUtf8(bridge.readAll()) + "\n})(); 0");
        QTRY_VERIFY(evaluate("sent.some((m) => m.type === 'ready')").toBool());
        const QString reported = evaluate(
            "const fire = (id, name, paused) => {"
            "  const video = document.getElementById(id);"
            "  Object.defineProperty(video, 'paused', { value: paused, configurable: true });"
            "  video.dispatchEvent(new Event(name));"
            "};"
            "sent.length = 0;"
            "fire('b', 'play', false);" // the next track starts in the other element
            "fire('a', 'pause', true);" // the old one stopping says nothing about the music
            "fire('b', 'pause', true);"
            "fire('b', 'play', false);"
            "sent.filter((m) => m.type === 'playback').map((m) => m.paused ? 'paused' : 'playing').join()").toString();
        QCOMPARE(reported, "playing,paused,playing");
    }
    void resumeIsParked()
    {
        saveLast(42);
        Objects o;
        o.player.resumeLast();
        QVERIFY(o.player.hasSong());
        QCOMPARE(o.player.title(), "Song");
        QCOMPARE(o.player.position(), 42.0);
        QCOMPARE(o.player.duration(), 200.0);
        QVERIFY(o.player.isPaused());
        QVERIFY(!o.player.isLoading());
        QVERIFY(!o.player.findChild<QObject *>("playerPage"));
    }
    void resumeCanBeOff()
    {
        saveLast(42);
        QSettings().setValue("app/resumeOnStart", false);
        Objects o;
        o.player.resumeLast();
        QVERIFY(!o.player.hasSong());
    }
    void seekWhileParked()
    {
        saveLast(42);
        Objects o;
        o.player.resumeLast();
        o.player.seekBy(10);
        QCOMPARE(o.player.position(), 52.0);
        o.player.seekBy(-100);
        QCOMPARE(o.player.position(), 0.0);
        o.player.seek(9999);
        QCOMPARE(o.player.position(), 200.0);
        o.player.seek(qQNaN());
        QCOMPARE(o.player.position(), 200.0);
        QVERIFY(!o.player.findChild<QObject *>("playerPage"));
    }
    void playLoadsThePage()
    {
        saveLast(42);
        Objects o;
        o.player.resumeLast();
        o.player.play();
        QVERIFY(o.player.isLoading());
        QVERIFY(o.player.findChild<QObject *>("playerPage"));
        QCOMPARE(o.player.position(), 42.0);
        o.player.pause();
        QVERIFY(!o.player.isLoading());
    }
    void modesArePersistent()
    {
        {
            Objects o;
            QCOMPARE(o.player.repeatMode(), "NONE");
            o.player.setRepeatMode("ONE");
            o.player.toggleShuffle();
        }
        Objects o;
        QCOMPARE(o.player.repeatMode(), "ONE");
        QVERIFY(o.player.isShuffled());
        o.player.cycleRepeat();
        QCOMPARE(o.player.repeatMode(), "NONE");
        o.player.cycleRepeat();
        QCOMPARE(o.player.repeatMode(), "ALL");
        o.player.setRepeatMode("nonsense");
        QCOMPARE(o.player.repeatMode(), "ALL");
    }
    void pausedWhileThePlaylistOpens()
    {
        Objects o;
        o.player.playTarget({{"playlistId", "PLx"}}, {{"title", "Picked"}});
        QVERIFY(o.player.isLoading());
        o.player.pause();
        QVERIFY(!o.player.isLoading());
        QCOMPARE(o.player.title(), "Picked");
        o.player.play();
        QVERIFY(o.player.isLoading());
    }
    void unavailableTrack()
    {
        Objects o;
        QSignalSpy notices(&o.player, &Player::notice);
        o.player.playItem({{"kind", "track"}, {"videoId", "x"}, {"available", false}});
        QCOMPARE(notices.count(), 1);
        QVERIFY(!o.player.hasSong());
        o.player.playTarget({});
        QCOMPARE(notices.count(), 2);
    }

    void links_data()
    {
        QTest::addColumn<QString>("link");
        QTest::addColumn<QString>("page");
        QTest::addColumn<QString>("argument");
        QTest::newRow("playlist") << "https://music.youtube.com/playlist?list=PLabc" << "playlist" << "VLPLabc";
        QTest::newRow("album") << "https://music.youtube.com/browse/MPREb_abc" << "album" << "MPREb_abc";
        QTest::newRow("artist") << "rutawave://channel/UCabc" << "artist" << "UCabc";
        QTest::newRow("podcast") << "https://music.youtube.com/podcast/PLabc" << "podcast" << "MPSPPLabc";
        QTest::newRow("explore") << "rutawave://explore" << "explore" << "";
        QTest::newRow("search") << "https://music.youtube.com/search?q=pink+floyd" << "search" << "pink floyd";
        QTest::newRow("search with a plus") << "https://music.youtube.com/search?q=C%2B%2B+song" << "search" << "C++ song";
        QTest::newRow("other host") << "https://example.com/playlist?list=PLabc" << "" << "";
        QTest::newRow("not https") << "http://music.youtube.com/playlist?list=PLabc" << "" << "";
        QTest::newRow("bad id") << "https://music.youtube.com/playlist?list=a%20b" << "" << "";
        QTest::newRow("script") << "javascript:alert(1)" << "" << "";
    }
    void links()
    {
        QFETCH(QString, link);
        QFETCH(QString, page);
        QFETCH(QString, argument);
        Objects o;
        QSignalSpy routes(&o.app, &App::navigate);
        o.app.openLink(link);
        QCOMPARE(routes.count(), page.isEmpty() ? 0 : 1);
        if (page.isEmpty())
            return;
        const QVariantMap route = routes.first().first().toMap();
        QCOMPARE(route["page"].toString(), page);
        QCOMPARE(route[page == "search" ? "query" : "browseId"].toString(), argument);
    }

    void guestIsAskedToSignIn()
    {
        Objects o;
        QSignalSpy prompts(&o.app, &App::signInPrompt);
        o.app.rate("abc", "LIKE");
        o.app.subscribe("UCabc", true);
        o.app.setSaved("PLabc", true);
        QCOMPARE(prompts.count(), 3);
    }
    void settingsAreSharedWithQml()
    {
        // Otherwise QML has a second object, and what is chosen there reaches the program only after a restart.
        QVERIFY(!std::is_default_constructible_v<Settings>);
        Settings settings{nullptr};
        QCOMPARE(Settings::create(nullptr, nullptr), &settings);
    }
    void settingsAreStored()
    {
        {
            Settings settings{nullptr};
            QVERIFY(settings.showTray);
            settings.setProperty("showTray", false);
            settings.setProperty("startPage", "last");
        }
        QSettings().sync();
        const Settings settings{nullptr};
        QVERIFY(!settings.showTray);
        QCOMPARE(settings.startPage, "last");
        QVERIFY(settings.closeToTray);
    }
    void themes()
    {
        QTemporaryDir folder;
        const QString picture = folder.filePath("blue.png"), text = folder.filePath("text.png");
        QImage image(4000, 1000, QImage::Format_ARGB32);
        image.fill(Qt::blue);
        QVERIFY(image.save(picture));
        QFile file(text);
        QVERIFY(file.open(QIODevice::WriteOnly) && file.write("not a picture") > 0);
        file.close();
        QString copy;
        {
            Objects o;
            const QColor plain = o.app.themeBase();
            QCOMPARE(plain, QColor(0x31, 0x31, 0x31));
            QSignalSpy changes(&o.app, &App::themeChanged);
            saveLast(42);
            o.player.resumeLast(); // no cover: nothing to take a colour from
            QCOMPARE(changes.count(), 0);
            o.settings.setProperty("theme", "ocean");
            QCOMPARE(changes.count(), 1);
            QVERIFY(o.app.themeBase() != plain);
            o.settings.setProperty("showTray", false);
            QCOMPARE(changes.count(), 1);
            emit o.player.songChanged(); // a chosen theme stays whatever plays
            QCOMPARE(changes.count(), 1);

            o.settings.setProperty("theme", "system");
            const QPalette before = QGuiApplication::palette();
            QPalette light = before;
            light.setColor(QPalette::Window, QColor(0xef, 0xf0, 0xf1));
            light.setColor(QPalette::Accent, QColor(0x3d, 0xae, 0xe9));
            QApplication::setPalette(light);
            QTRY_VERIFY(o.app.themeAccent().hslHue() == QColor(0x3d, 0xae, 0xe9).hslHue());
            QVERIFY(o.app.themeBase().valueF() < 0.25); // the text is white
            QApplication::setPalette(before);
            o.settings.setProperty("theme", "custom"); // nothing chosen yet
            QCOMPARE(o.app.themeBase(), plain);
            o.settings.setProperty("themeBase", "#102030");
            o.settings.setProperty("themeAccent", "#ffee00");
            QCOMPARE(o.app.themeBase(), QColor(0x10, 0x20, 0x30));
            QCOMPARE(o.app.themeAccent(), QColor(0xff, 0xee, 0x00));
            QVERIFY(!o.app.themeLight());
            o.settings.setProperty("themeBase", "#ffffff"); // dark text on it, and an accent that can be seen
            QVERIFY(o.app.themeLight());
            o.settings.setProperty("themeAccent", "#ffffff");
            QVERIFY(o.app.themeAccent().valueF() < 0.9);
            o.settings.setProperty("themeText", "light");
            QVERIFY(!o.app.themeLight());
            o.settings.setProperty("themeText", "");
            o.settings.setProperty("theme", "no such theme");
            QCOMPARE(o.app.themeBase(), plain);

            QVERIFY(!o.app.setThemeImage(text));
            QVERIFY(!o.app.setThemeImage(folder.filePath("missing.png")));
            QVERIFY(o.app.themeImage().isEmpty());
            QVERIFY(o.app.setThemeImage(picture));
            const QString first = o.settings.themeImage;
            QVERIFY(QFile::exists(first));
            QCOMPARE(QImage(first).size(), QSize(1920, 480));
            QVERIFY(o.app.themeBase().blue() > o.app.themeBase().red());
            const QColor behind = o.app.themeBase();
            QCOMPARE(qRound(o.app.themeVeil().alphaF() * 100), 72);
            QVERIFY(!o.app.themeLight());
            o.settings.setProperty("themeShade", 90);
            QVERIFY(o.app.themeLight() && o.app.themeBase().valueF() > 0.9 && o.app.themeVeil().valueF() > 0.9);
            o.settings.setProperty("themeText", "light");
            QVERIFY(!o.app.themeLight() && o.app.themeBase() == behind);
            o.settings.setProperty("themeText", "");
            o.settings.setProperty("themeShade", -72);
            o.settings.setProperty("themeAccent", "#00cc88");
            QCOMPARE(o.app.themeAccent(), QColor(0x00, 0xcc, 0x88));
            QCOMPARE(o.app.themeBase(), behind);
            QVERIFY(!o.app.themeImage().isEmpty());
            o.settings.setProperty("themeShowsImage", false); // back to the colour, and to the picture again
            QVERIFY(o.app.themeImage().isEmpty());
            QCOMPARE(o.app.themeAccent(), QColor(0x00, 0xcc, 0x88));
            o.settings.setProperty("themeShowsImage", true);
            QCOMPARE(o.app.themeBase(), behind);
            QTest::qWait(5);
            QVERIFY(o.app.setThemeImage(picture));
            copy = o.settings.themeImage;
            QVERIFY(copy != first && !QFile::exists(first) && QFile::exists(copy));
        }
        QVERIFY(QFile::remove(picture)); // the app has its own copy
        {
            Objects o;
            QCOMPARE(o.app.themeImage(), QUrl::fromLocalFile(copy).toString());
            QCOMPARE(o.app.themeAccent(), QColor(0x00, 0xcc, 0x88));
        }
        QVERIFY(QFile::remove(copy));
        Objects o;
        QVERIFY(o.app.themeImage().isEmpty()); // the user's colour instead
        QCOMPARE(o.app.themeBase(), QColor(0xff, 0xff, 0xff));
    }
#ifdef Q_OS_LINUX
    void restartPlasma()
    {
        QTemporaryDir folder; // a systemctl of our own, not the real one
        QFile fake(folder.filePath("systemctl"));
        const auto write = [&](const char *end) {
            QVERIFY(fake.open(QIODevice::WriteOnly) && fake.write("#!/bin/sh\necho \"$@\" > \"$0.log\"\n") > 0 && fake.write(end) > 0);
            fake.close();
            QVERIFY(fake.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        };
        const QByteArray path = qgetenv("PATH");
        const auto restore = qScopeGuard([&] { qputenv("PATH", path); });
        qputenv("PATH", folder.path().toUtf8());
        Objects o;
        QSignalSpy toasts(&o.app, &App::toast);
        o.app.restartPlasma(); // there is none
        QTRY_COMPARE(toasts.count(), 1);
        write("exit 0\n");
        o.app.restartPlasma();
        QFile log(fake.fileName() + ".log");
        QTRY_VERIFY(log.exists() && log.size() > 0);
        QVERIFY(log.open(QIODevice::ReadOnly));
        QCOMPARE(log.readAll().trimmed(), QByteArray("--user try-restart plasma-plasmashell.service"));
        QTest::qWait(200);
        QCOMPARE(toasts.count(), 1);
        write("exit 1\n");
        o.app.restartPlasma();
        QTRY_COMPARE(toasts.count(), 2);
    }
#endif
    void translation()
    {
        QSettings().setValue("app/language", "uk");
        Objects o;
        QCOMPARE(o.app.t("Play"), QStringLiteral("Відтворити"));
        QCOMPARE(o.app.t("No such key"), "No such key");
        QVERIFY(o.app.t("Added to %1", "100%2").contains("100%2")); // a title is not a pattern

        // The interface follows a change of the language at once.
        QQmlEngine engine;
        App::create(&engine, &engine);
        engine.globalObject().setProperty("app", engine.newQObject(&o.app));
        QQmlComponent component(&engine);
        component.setData("import QtQml; QtObject { property string play: app.t('Play'); property string added: app.t('Added to %1', 'A') }", {});
        const std::unique_ptr<QObject> object(component.create());
        QVERIFY2(object, qPrintable(component.errorString()));
        QCOMPARE(object->property("play").toString(), QStringLiteral("Відтворити"));
        o.settings.setProperty("language", "en");
        QTRY_COMPARE(object->property("play").toString(), "Play");
        QCOMPARE(object->property("added").toString(), "Added to A");
    }
};

int main(int argc, char *argv[])
{
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
    QApplication app(argc, argv);
    QApplication::setApplicationName("rutawave-test");
    QApplication::setOrganizationName("rutawave-test");
    AppTest test;
    return QTest::qExec(&test, argc, argv);
}
#include "tst_app.moc"
