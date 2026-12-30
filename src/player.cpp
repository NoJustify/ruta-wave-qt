#include "player.h"
#include "innertube.h"
#include "parser.h"
#include "session.h"

#include <QFile>
#include <QJSEngine>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QUrlQuery>
#include <QWebChannel>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineScript>
#include <QWebEngineScriptCollection>
#include <QWebEngineUrlRequestInterceptor>
#include <algorithm>
#include <cmath>
#include <tuple>
#include <utility>

Q_LOGGING_CATEGORY(lcPlayer, "rutawave.player")

namespace {
constexpr int kLoadTimeout = 20000;
constexpr int kMaxAttempts = 2;
constexpr int kStablePlayback = 30000;
constexpr int kMaxEnqueue = 50;
constexpr int kLikesPages = 5; // about 500 of the latest likes
constexpr int kPlayCheck = 5000;
constexpr int kQueueSettle = 3000;
constexpr int kRepeatSettle = 250;
constexpr int kRepeatCheck = 1500;
constexpr int kParkAfter = 10 * 60 * 1000;
const QStringList kRepeatModes{QStringLiteral("NONE"), QStringLiteral("ALL"), QStringLiteral("ONE")};
const QString kHost = QStringLiteral("music.youtube.com");

QString resource(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        qCCritical(lcPlayer) << "missing resource" << path;
    return QString::fromUtf8(file.readAll());
}

QWebEngineScript script(const QString &name, const QString &source, QWebEngineScript::InjectionPoint when)
{
    QWebEngineScript script;
    script.setName(name);
    script.setSourceCode(source);
    script.setInjectionPoint(when);
    script.setWorldId(QWebEngineScript::MainWorld);
    script.setRunsOnSubFrames(false);
    return script;
}

QString str(const QVariantMap &map, const char *key) { return map.value(QLatin1String(key)).toString(); }
QString bare(const QString &browseId) { return browseId.startsWith(QLatin1String("VL")) ? browseId.mid(2) : browseId; }
QString firstArtist(const QVariantMap &item)
{
    const QVariantList artists = item.value(QStringLiteral("artists")).toList();
    return artists.isEmpty() ? str(item, "subtitle") : str(artists.first().toMap(), "name");
}
} // namespace

// Nobody sees the page, so its covers and fonts are not downloaded. Everything else, ads included, is left alone.
class ArtworkBlocker : public QWebEngineUrlRequestInterceptor {
public:
    using QWebEngineUrlRequestInterceptor::QWebEngineUrlRequestInterceptor;
    void interceptRequest(QWebEngineUrlRequestInfo &info) override
    {
        const QString host = info.requestUrl().host();
        const auto within = [&host](QLatin1String domain) { return host == domain || (host.endsWith(domain) && host.at(host.size() - domain.size() - 1) == QLatin1Char('.')); };
        const bool cover = info.resourceType() == QWebEngineUrlRequestInfo::ResourceTypeImage
            && (within(QLatin1String("ytimg.com")) || within(QLatin1String("googleusercontent.com")) || within(QLatin1String("ggpht.com")));
        if (cover || info.resourceType() == QWebEngineUrlRequestInfo::ResourceTypeFontResource)
            info.block(true);
    }
};

class PlayerPage : public QWebEnginePage {
public:
    PlayerPage(QWebEngineProfile *profile, Player *player)
        : QWebEnginePage(profile, player)
        , m_player(player)
    {
        setObjectName(QStringLiteral("playerPage"));
        setUrlRequestInterceptor(new ArtworkBlocker(this));
    }

protected:
    bool acceptNavigationRequest(const QUrl &url, NavigationType, bool isMainFrame) override
    {
        if (!isMainFrame || (url.scheme() == QLatin1String("https") && url.host() == kHost))
            return true;
        qCInfo(lcPlayer) << "blocked navigation to" << url.host();
        if (url.host().startsWith(QLatin1String("consent.")) || url.host() == QLatin1String("accounts.google.com"))
            emit m_player->webPromptNeeded(url);
        return false;
    }
    // "Leave site?" would otherwise block the next track.
    bool javaScriptConfirm(const QUrl &, const QString &) override { return true; }
    void javaScriptAlert(const QUrl &, const QString &) override { }
    void javaScriptConsoleMessage(JavaScriptConsoleMessageLevel, const QString &message, int line, const QString &source) override
    {
        qCDebug(lcPlayer) << "console" << source.section(QLatin1Char('?'), 0, 0) << line << message.left(300);
    }

private:
    Player *m_player;
};

PageBridge::PageBridge(Player *player, QObject *parent)
    : QObject(parent)
    , m_player(player)
{
}

void PageBridge::postMessage(const QString &document, const QString &message) { m_player->postMessage(document, message); }

Player::Player(Session *session, InnerTube *api, QObject *parent)
    : QObject(parent)
    , m_session(session)
    , m_api(api)
{
    s_instance = this;
    // YouTube may stop sending a track part-way, most often to guests. Say so instead of spinning for ever.
    m_stall.setSingleShot(true);
    m_stall.setInterval(12000);
    connect(&m_stall, &QTimer::timeout, this, [this] {
        emit notice(m_session->isSignedIn() ? QStringLiteral("YouTube stopped sending this track. Try another one.")
                                            : QStringLiteral("YouTube stopped sending this track. Signing in may help."));
    });
    connect(this, &Player::stateChanged, this, [this] {
        if (!m_buffering || m_paused || m_starting)
            m_stall.stop();
        else if (!m_stall.isActive())
            m_stall.start();
        if (m_ready && m_paused && !m_starting && !m_ad) {
            if (!m_idle.isActive())
                m_idle.start();
        } else {
            m_idle.stop();
        }
    });
    m_repeatSync.setSingleShot(true);
    m_queueWait.setSingleShot(true);
    connect(&m_queueWait, &QTimer::timeout, this, [this] {
        if (m_pickFailed) { // and the page had nothing to go on with
            m_pickFailed = false;
            m_paused = true;
            returnToSong();
            emit stateChanged();
        }
        emit queueChanged();
    });
    connect(&m_repeatSync, &QTimer::timeout, this, &Player::syncRepeat);
    m_playCheck.setSingleShot(true);
    m_playCheck.setInterval(kPlayCheck);
    connect(&m_playCheck, &QTimer::timeout, this, &Player::revive);
    m_idle.setSingleShot(true);
    m_idle.setInterval(kParkAfter);
#ifndef NDEBUG
    if (const int seconds = qEnvironmentVariableIntValue("RUTAWAVE_PARK"); seconds > 0) // for a check
        m_idle.setInterval(seconds * 1000);
#endif
    connect(&m_idle, &QTimer::timeout, this, &Player::park);
    m_volume = std::clamp(m_settings.value(QStringLiteral("player/volume"), 1.0).toDouble(), 0.0, 1.0);
    m_muted = m_settings.value(QStringLiteral("player/muted"), false).toBool();
    if (const QString mode = m_settings.value(QStringLiteral("player/repeat")).toString(); kRepeatModes.contains(mode))
        m_repeat = mode;
    m_shuffled = m_settings.value(QStringLiteral("player/shuffle"), false).toBool();
    m_watchdog.setSingleShot(true);
    connect(&m_watchdog, &QTimer::timeout, this, &Player::reload);
    m_skip.setSingleShot(true);
    m_skip.setInterval(2000);
    connect(&m_skip, &QTimer::timeout, this, &Player::next);
    // The track and queue belong to the identity that started them.
    connect(session, &Session::identityChanged, this, [this] {
        m_settings.remove(QStringLiteral("player/last"));
        reset();
    });
}

Player *Player::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

Player::~Player()
{
    savePosition();
    delete m_page; // before the profile it uses
}

// MARK: Page

void Player::ensurePage()
{
    if (m_page)
        return;
    m_page = new PlayerPage(m_session->profile(), this);
    auto *channel = new QWebChannel(m_page);
    channel->registerObject(QStringLiteral("player"), new PageBridge(this, channel));
    m_page->setWebChannel(channel, QWebEngineScript::MainWorld);

    // Everything stays inside one function: the page sees only the frozen `__bridge`.
    const QString bridge = QStringLiteral("(() => {\nif (location.host !== 'music.youtube.com' || !window.qt) return;\n%1\n"
                                          "const queued = []; let target = null; const id = String(performance.timeOrigin);\n"
                                          "const post = (message) => { const text = JSON.stringify(message); target ? target.postMessage(id, text) : queued.push(text); };\n"
                                          "new QWebChannel(qt.webChannelTransport, (channel) => { target = channel.objects.player;"
                                          " for (const text of queued.splice(0)) target.postMessage(id, text); });\n%2\n})();")
                               .arg(resource(QStringLiteral(":/qtwebchannel/qwebchannel.js")), resource(QStringLiteral(":/js/bridge.js")));
    m_page->scripts().insert(script(QStringLiteral("setup"), resource(QStringLiteral(":/js/setup.js")), QWebEngineScript::DocumentCreation));
    m_page->scripts().insert(script(QStringLiteral("bridge"), bridge, QWebEngineScript::DocumentReady));

    connect(m_page, &QWebEnginePage::loadFinished, this, [this](bool ok) {
        // A blocked redirect or a superseded load also ends here; the watchdog decides.
        if (!ok && m_superseded > 0) {
            --m_superseded; // the load before this one, not a failure of the current one
            return;
        }
        m_loading = false;
        if (!ok && m_watchdog.isActive())
            m_watchdog.start(5000);
    });
    connect(m_page, &QWebEnginePage::renderProcessTerminated, this, [this](QWebEnginePage::RenderProcessTerminationStatus status, int) {
        if (status != QWebEnginePage::NormalTerminationStatus)
            crashed();
    });
}

void Player::destroyPage()
{
    m_watchdog.stop();
    m_skip.stop();
    m_playCheck.stop();
    if (m_page) {
        m_page->deleteLater();
        m_page = nullptr;
    }
    m_ready = m_buffering = m_ad = m_adHeld = m_loading = false;
    m_superseded = 0;
}

// Gives the page's memory back; play() brings it up again at the same place.
void Player::park()
{
    if (!m_page || m_song.isEmpty() || !m_pending.isEmpty() || !m_paused || m_starting || m_resolving)
        return;
    savePosition();
    snapshotForRestore();
    destroyPage();
    emit stateChanged();
}

void Player::reset()
{
    ++m_requestId;
    destroyPage();
    m_song.clear();
    m_pending.clear();
    m_details.clear();
    m_queue.clear();
    m_queueBefore = {};
    m_pickFailed = false;
    m_queueWait.stop();
    m_queueOffset = 0;
    m_elapsed = 0;
    m_paused = true;
    m_starting = m_resolving = m_queueEdited = m_detailsLoading = false;
    m_whenUp.clear();
    m_attempts = 0;
    m_like = QStringLiteral("INDIFFERENT");
    m_ratings.clear();
    m_ownRatings.clear();
    ++m_ratingsVersion;
    m_likesAsked = false;
    m_targetVideo.clear();
    m_targetList.clear();
    m_songList.clear();
    m_document.clear();
    m_resumeAt = -1;
    m_restoreQueue.clear();
    m_holdPause = m_wantsPlay = false;
    emit songChanged();
    emit detailsChanged();
    emit stateChanged();
    emit queueChanged();
    emit likeChanged();
    emit ratingsChanged();
}

void Player::load(const QString &videoId, const QString &playlistId, double resumeAt)
{
    m_targetVideo = videoId;
    m_targetList = playlistId;
    m_resumeAt = resumeAt;
    m_holdPause = resumeAt >= 0;
    m_wantsPlay = !m_holdPause;
    m_restoreQueue.clear();
    m_whenUp.clear();
    m_queueEdited = false;
    m_attempts = 0;
    m_unavailable = 0;
    m_skip.stop();
    setStarting(m_wantsPlay);
    navigate();
}

void Player::navigate()
{
    ensurePage();
    QUrlQuery watch;
    watch.addQueryItem(QStringLiteral("v"), m_targetVideo);
    // A restored queue is added by hand; loading the playlist as well would put its tracks first.
    if (!m_targetList.isEmpty() && m_restoreQueue.isEmpty())
        watch.addQueryItem(QStringLiteral("list"), m_targetList);
    QUrl url(QStringLiteral("https://music.youtube.com/watch"));
    url.setQuery(watch);
    if (m_session->isSignedIn()) {
        // The site keeps the last account it switched to, so signed-in playback goes through its own switch.
        QString query = QStringLiteral("action_handle_signin=true&authuser=0&skip_identity_prompt=true");
        if (!m_session->pageId().isEmpty())
            query += QStringLiteral("&pageid=") + m_session->pageId();
        query += QStringLiteral("&next=") + QString::fromLatin1(QUrl::toPercentEncoding(QStringLiteral("/watch?") + watch.toString()));
        url = QUrl(QStringLiteral("https://music.youtube.com/signin"));
        url.setQuery(query);
    }
    m_staleDocument = m_document;
    m_playCheck.stop();
    m_ready = false;
    m_buffering = false;
    m_ad = m_adHeld = false;
    m_watchdog.start(kLoadTimeout);
    if (m_loading)
        ++m_superseded;
    m_loading = true;
    m_page->load(url);
    emit stateChanged();
}

void Player::reload()
{
    if (m_targetVideo.isEmpty())
        return;
    if (m_attempts >= kMaxAttempts) {
        qCWarning(lcPlayer) << "gave up loading";
        failStart(QStringLiteral("Playback didn't start. Try again"));
        return;
    }
    ++m_attempts;
    qCInfo(lcPlayer) << "reload, attempt" << m_attempts;
    navigate();
}

// After a failed pick the song before it is shown again: Play must bring that one back, with its queue.
void Player::returnToSong()
{
    if (m_song.isEmpty() || (m_targetVideo == videoId() && m_targetList == m_songList))
        return;
    m_targetVideo = videoId();
    m_targetList = m_songList;
    destroyPage();
    m_resumeAt = m_elapsed;
    m_holdPause = true;
    m_restoreQueue.clear();
    std::tie(m_queue, m_queueOffset) = std::exchange(m_queueBefore, {});
}

void Player::failStart(const QString &text)
{
    m_watchdog.stop();
    m_wantsPlay = m_resolving = false;
    m_whenUp.clear();
    m_pending.clear();
    m_paused = true;
    setStarting(false);
    returnToSong();
    m_queueWait.stop();
    emit queueChanged();
    emit songChanged();
    emit detailsChanged();
    emit notice(text);
}

// The page is about to be replaced: remember what the user heard and would hear next.
void Player::snapshotForRestore()
{
    if (m_resumeAt >= 0)
        return;
    m_wantsPlay = !m_paused;
    m_holdPause = true; // until the saved position is reached, so nothing sounds from 0:00
    m_resumeAt = m_elapsed;
    m_restoreQueue.clear();
    // An untouched queue comes back whole with its playlist.
    if (!m_targetList.isEmpty() && !m_queueEdited && !m_shuffled)
        return;
    const int current = queueIndex();
    for (int i = current + 1; current >= 0 && i < m_queue.size() && m_restoreQueue.size() < kMaxEnqueue; ++i)
        m_restoreQueue.append(str(m_queue.at(i).toMap(), "videoId"));
}

void Player::crashed()
{
    qCWarning(lcPlayer) << "web process terminated";
    snapshotForRestore();
    setStarting(m_wantsPlay);
    reload();
}

// MARK: Commands

void Player::run(const QString &action, const QJsonArray &args)
{
    if (!m_page)
        return;
    const QString json = QString::fromUtf8(QJsonDocument(QJsonArray{action, args}).toJson(QJsonDocument::Compact));
    m_page->runJavaScript(QStringLiteral("window.__bridge && window.__bridge.run(...%1); 0").arg(json));
}

bool Player::command(const QString &action, const QJsonArray &args)
{
    if (!m_ready || !m_page)
        return false;
    run(action, args);
    return true;
}

// Runs a command now, or loads the page for it and runs it once the song is up.
void Player::runWhenUp(const QString &action, const QJsonArray &args)
{
    if (m_ready && m_resumeAt < 0) {
        run(action, args);
        return;
    }
    if (m_targetVideo.isEmpty())
        return;
    m_whenUp.append({action, args});
    if (!m_watchdog.isActive()) {
        m_attempts = 0;
        navigate();
    }
}

void Player::play()
{
    if (m_resolving) {
        m_resolvePaused = false;
        setStarting(true);
        return;
    }
    if (m_targetVideo.isEmpty())
        return;
    m_skip.stop();
    if (!m_ready || m_resumeAt >= 0) {
        // The page is not up yet, or has not sought to the saved position.
        m_wantsPlay = true;
        m_holdPause = m_resumeAt >= 0; // handleSong() lets go after the seek
        setStarting(true);
        if (!m_watchdog.isActive()) {
            m_attempts = 0;
            navigate();
        }
        return;
    }
    m_holdPause = false;
    run(QStringLiteral("play"));
    m_playCheck.start();
}

// The page did not start on play: open it again at the same place, rather than leave a button that does nothing.
void Player::revive()
{
    if (!m_ready || !m_paused || m_ad || m_resumeAt >= 0 || m_song.isEmpty() || !m_pending.isEmpty())
        return;
    qCWarning(lcPlayer) << "play had no effect";
    snapshotForRestore();
    m_wantsPlay = true;
    m_attempts = 0;
    setStarting(true);
    reload();
}

void Player::pause()
{
    if (m_resolving) {
        // The pick stays, and opens paused.
        m_resolvePaused = true;
        setStarting(false);
        return;
    }
    ++m_requestId; // a pick still being resolved must not sound later
    m_skip.stop();
    m_playCheck.stop();
    if (m_starting || !m_ready) {
        m_wantsPlay = false;
        m_holdPause = true;
        setStarting(false);
    }
    command(QStringLiteral("pause"));
}

void Player::togglePlay()
{
    if (m_starting || !m_paused)
        pause();
    else
        play();
}

void Player::next()
{
    if (m_ad || m_resolving)
        return;
    if (m_ready && m_resumeAt < 0) {
        m_holdPause = false;
        run(QStringLiteral("next"));
    } else if (m_pending.isEmpty() && !m_song.isEmpty()) {
        runWhenUp(QStringLiteral("next"));
        setStarting(true);
    }
}

void Player::previous()
{
    if (m_ad || m_resolving)
        return;
    if (m_ready && m_resumeAt < 0) {
        m_holdPause = false;
        run(QStringLiteral("previous"));
    } else if (m_pending.isEmpty() && !m_song.isEmpty()) {
        seek(0);
        play();
    }
}

void Player::seek(double seconds)
{
    if (m_ad || !std::isfinite(seconds) || !m_pending.isEmpty() || m_song.isEmpty())
        return;
    const double at = duration() > 0 ? std::clamp(seconds, 0.0, duration()) : std::max(0.0, seconds);
    if (m_resumeAt >= 0)
        m_resumeAt = at; // the page is not up; it will open here
    else if (!command(QStringLiteral("seekTo"), {at}))
        return;
    m_elapsed = at;
    emit positionChanged();
    emit seeked();
}

void Player::seekBy(double delta) { seek(m_elapsed + delta); }

void Player::setVolume(double level)
{
    m_volume = std::clamp(level, 0.0, 1.0);
    m_settings.setValue(QStringLiteral("player/volume"), m_volume);
    if (m_muted && level > 0)
        toggleMute();
    command(QStringLiteral("setVolume"), {std::round(m_volume * 100)});
    emit volumeChanged();
}

void Player::toggleMute()
{
    m_muted = !m_muted;
    m_settings.setValue(QStringLiteral("player/muted"), m_muted);
    command(m_muted ? QStringLiteral("mute") : QStringLiteral("unmute"));
    emit volumeChanged();
}

void Player::cycleRepeat() { setRepeatMode(kRepeatModes.at((kRepeatModes.indexOf(m_repeat) + 1) % kRepeatModes.size())); }

void Player::setRepeatMode(const QString &mode)
{
    const qsizetype wanted = kRepeatModes.indexOf(mode);
    if (wanted < 0 || mode == m_repeat)
        return;
    m_repeat = mode;
    m_settings.setValue(QStringLiteral("player/repeat"), mode);
    m_repeatTries = 0;
    m_repeatSync.start(kRepeatSettle);
    emit modesChanged();
}

// The user's choice wins over the page's. The site has only a button that steps through the modes, and right
// after a load it may ignore a press, so the outcome is checked.
void Player::syncRepeat()
{
    if (!m_ready || m_pageRepeat == m_repeat || !kRepeatModes.contains(m_pageRepeat) || m_repeatTries >= 5)
        return;
    ++m_repeatTries;
    for (qsizetype i = (kRepeatModes.indexOf(m_repeat) - kRepeatModes.indexOf(m_pageRepeat) + 3) % 3; i > 0; --i)
        run(QStringLiteral("cycleRepeat"));
    m_repeatSync.start(kRepeatCheck);
}

void Player::toggleShuffle()
{
    m_settings.setValue(QStringLiteral("player/shuffle"), !m_shuffled);
    if (command(QStringLiteral("toggleShuffle")))
        return; // the page reports the change
    m_shuffled = !m_shuffled;
    emit modesChanged();
}

void Player::setLike(const QString &status)
{
    if (status == m_like)
        return;
    m_like = status;
    emit likeChanged();
}

void Player::setRating(const QString &videoId, const QString &status)
{
    m_ownRatings.insert(videoId);
    m_ratings.insert(videoId, status);
    ++m_ratingsVersion;
    if (videoId == this->videoId())
        setLike(status);
    emit ratingsChanged();
    emit songRated(videoId, status);
}

// What the site says about a song. True when it is news; the caller announces it.
bool Player::learnRating(const QString &videoId, const QString &status)
{
    if (videoId.isEmpty() || status.isEmpty() || m_ownRatings.contains(videoId) || m_ratings.value(videoId) == status)
        return false;
    m_ratings.insert(videoId, status);
    ++m_ratingsVersion;
    return true;
}

// The site's queue does not say what is liked, so the latest likes are read once from Liked Music.
void Player::loadLikes(const QString &more, int page)
{
    if (page == 0 && (m_likesAsked || !m_session->isSignedIn()))
        return;
    m_likesAsked = true;
    const QVariantMap args = more.isEmpty() ? QVariantMap{{QStringLiteral("browseId"), QStringLiteral("VLLM")}} : QVariantMap{{QStringLiteral("token"), more}};
    m_api->read(more.isEmpty() ? QStringLiteral("playlist") : QStringLiteral("playlistMore"), args, this, [this, page](const QVariantMap &list, const QString &error) {
        // Signed out meanwhile: the answer belongs to someone else.
        if (!error.isEmpty() || !m_likesAsked)
            return;
        bool news = false;
        for (const QVariant &entry : list.value(QStringLiteral("items")).toList())
            news = learnRating(str(entry.toMap(), "videoId"), QStringLiteral("LIKE")) || news;
        if (news) {
            if (const QString known = ratingOf(videoId()); !known.isEmpty())
                setLike(known);
            emit ratingsChanged();
        }
        if (const QString next = str(list, "more"); !next.isEmpty() && page + 1 < kLikesPages)
            loadLikes(next, page + 1);
    });
}

bool Player::canRate() const
{
    return m_session->isSignedIn() && !videoId().isEmpty() && m_pending.isEmpty();
}

bool Player::rate(const QString &status)
{
    const QString rated = videoId();
    if (rated.isEmpty() || !m_pending.isEmpty())
        return false; // another song is on its way: the like button shows nothing to change
    if (!m_session->isSignedIn()) {
        emit notice(QStringLiteral("Sign in to like songs"));
        return true;
    }
    const QString previous = m_like;
    setRating(rated, status);
    m_api->write(status == QLatin1String("LIKE") ? QStringLiteral("like/like") : status == QLatin1String("DISLIKE") ? QStringLiteral("like/dislike") : QStringLiteral("like/removelike"),
                 {{QStringLiteral("target"), QJsonObject{{QStringLiteral("videoId"), rated}}}}, this, [=, this](const QVariantMap &, const QString &error) {
                     if (error.isEmpty())
                         return;
                     setRating(rated, previous);
                     emit notice(QStringLiteral("Couldn't update the rating"));
                 });
    return true;
}

// MARK: Queue

int Player::queueIndex() const
{
    for (int i = 0; i < m_queue.size(); ++i) {
        if (m_queue.at(i).toMap().value(QStringLiteral("selected")).toBool())
            return i;
    }
    return -1;
}

// A row travels with its identity, so the page can refuse a stale index.
QJsonArray Player::row(int index) const
{
    if (index < 0 || index >= m_queue.size())
        return {};
    const QVariantMap entry = m_queue.at(index).toMap();
    const QString setId = str(entry, "setId");
    return {m_queueOffset + index, str(entry, "videoId"), setId.isEmpty() ? QJsonValue() : QJsonValue(setId)};
}

void Player::jump(int index)
{
    const QJsonArray args = row(index);
    if (args.isEmpty())
        return;
    if (m_ready && m_resumeAt < 0) {
        m_holdPause = false;
        run(QStringLiteral("jump"), args);
        return;
    }
    const QVariantMap entry = m_queue.at(index).toMap();
    playTarget({{QStringLiteral("videoId"), str(entry, "videoId")}, {QStringLiteral("playlistId"), m_targetList}},
               {{QStringLiteral("title"), str(entry, "title")}, {QStringLiteral("subtitle"), str(entry, "artist")}, {QStringLiteral("thumb"), str(entry, "artwork")}});
}

// Rows are removed and moved in the page's own queue, by their place in it; while the page is away or still
// filling the queue, the places shown here are not its places.
bool Player::canEditQueue()
{
    if (m_ready && m_resumeAt < 0)
        return true;
    emit notice(QStringLiteral("Start playback to change the queue"));
    return false;
}

void Player::removeFromQueue(int index)
{
    if (const QJsonArray args = row(index); !args.isEmpty() && index != queueIndex() && canEditQueue()) {
        m_queueEdited = true;
        run(QStringLiteral("remove"), args);
    }
}

void Player::moveInQueue(int from, int to)
{
    QJsonArray args = row(from);
    if (args.isEmpty() || from == to || to < 0 || to >= m_queue.size() || !canEditQueue())
        return;
    args.append(m_queueOffset + to);
    m_queueEdited = true;
    run(QStringLiteral("move"), args);
}

// MARK: Starting playback

void Player::setStarting(bool starting)
{
    m_starting = starting;
    emit stateChanged();
}

void Player::setPending(const QVariantMap &item)
{
    m_pending.clear();
    if (!str(item, "title").isEmpty()) {
        m_pending = {{QStringLiteral("title"), item.value(QStringLiteral("title"))}, {QStringLiteral("artist"), firstArtist(item)},
                     {QStringLiteral("artwork"), item.value(QStringLiteral("thumb"))}};
    }
    emit songChanged();
    emit positionChanged();
    emit detailsChanged();
}

void Player::playItem(const QVariantMap &item)
{
    const QString kind = str(item, "kind");
    if (kind == QLatin1String("track")) {
        if (!item.value(QStringLiteral("available"), true).toBool()) {
            emit notice(QStringLiteral("This track is unavailable"));
            return;
        }
        // A load without a playlist leaves Up next with one row, so a lone track starts its mix.
        QString list = str(item, "playlistId");
        if (list.isEmpty())
            list = QStringLiteral("RDAMVM") + str(item, "videoId");
        playTarget({{QStringLiteral("videoId"), str(item, "videoId")}, {QStringLiteral("playlistId"), list}}, item);
    } else if (kind == QLatin1String("episode")) {
        playTarget({{QStringLiteral("videoId"), str(item, "videoId")}}, item);
    } else if (kind == QLatin1String("album") || kind == QLatin1String("playlist")) {
        QVariantMap target = item.value(QStringLiteral("play")).toMap();
        if (target.isEmpty() && kind == QLatin1String("playlist"))
            target = {{QStringLiteral("playlistId"), bare(str(item, "browseId"))}};
        playTarget(target, item);
    } else if (kind == QLatin1String("podcast")) {
        // Up next drops episode rows, so the show page names the first episode.
        const int id = newRequest();
        m_api->read(QStringLiteral("podcast"), {{QStringLiteral("browseId"), str(item, "browseId")}}, this, [=, this](const QVariantMap &page, const QString &) {
            if (id != m_requestId)
                return;
            for (const QVariant &episode : page.value(QStringLiteral("items")).toList()) {
                if (episode.toMap().value(QStringLiteral("available")).toBool()) {
                    playItem(episode.toMap());
                    return;
                }
            }
            emit notice(QStringLiteral("Couldn't play this"));
        });
    } else {
        playTarget(item);
    }
}

// A newer request replaces a pick whose first track is still being looked up; nothing else would end its wait.
int Player::newRequest()
{
    if (m_resolving) {
        m_resolving = false;
        m_pending.clear();
        setStarting(false);
        emit songChanged();
        emit detailsChanged();
    }
    return ++m_requestId;
}

void Player::playTarget(const QVariantMap &target, const QVariantMap &preview, bool shuffle)
{
    const QString videoId = str(target, "videoId");
    const QString list = str(target, "playlistId");
    if (videoId.isEmpty() && list.isEmpty()) {
        emit notice(QStringLiteral("Couldn't play this"));
        return;
    }
    const int id = newRequest();
    setPending(preview);
    m_shuffleOnce = shuffle;
    m_resolving = false;
    if (!videoId.isEmpty()) {
        expectQueue(videoId, list, preview);
        load(videoId, list);
        return;
    }
    // A playlist-only target has no first track yet; one `next` request finds it.
    m_resolving = true;
    m_resolvePaused = false;
    setStarting(true);
    command(QStringLiteral("pause"));
    m_api->read(QStringLiteral("next"), target, this, [=, this](const QVariantMap &page, const QString &) {
        if (id != m_requestId)
            return;
        const QVariantList items = page.value(QStringLiteral("items")).toList();
        if (items.isEmpty()) {
            failStart(QStringLiteral("Couldn't play this"));
            return;
        }
        m_resolving = false;
        const QString first = str(items.first().toMap(), "videoId");
        expectQueue(first, list, items.first().toMap());
        load(first, list, m_resolvePaused ? 0 : -1);
    });
}

void Player::startRadio(const QVariantMap &item)
{
    const QString kind = str(item, "kind");
    if (kind == QLatin1String("track")) {
        playTarget({{QStringLiteral("videoId"), str(item, "videoId")}, {QStringLiteral("playlistId"), QStringLiteral("RDAMVM") + str(item, "videoId")}}, item);
        return;
    }
    QString list = str(item.value(QStringLiteral("play")).toMap(), "playlistId");
    if (list.isEmpty())
        list = bare(str(item, "browseId"));
    if (kind == QLatin1String("artist")) {
        const int id = newRequest();
        m_api->read(QStringLiteral("artist"), {{QStringLiteral("browseId"), str(item, "browseId")}}, this, [=, this](const QVariantMap &page, const QString &) {
            if (id == m_requestId)
                playTarget(page.value(QStringLiteral("radio")).toMap(), item);
        });
        return;
    }
    playTarget({{QStringLiteral("playlistId"), QStringLiteral("RDAMPL") + list}}, item);
}

void Player::enqueueItem(const QVariantMap &item, bool playNext)
{
    if (!hasSong()) {
        playItem(item); // nothing to add to: start with it
        return;
    }
    const auto add = [this, playNext](const QJsonArray &ids) {
        m_queueEdited = true;
        runWhenUp(QStringLiteral("enqueue"), {ids, playNext});
        emit notice(playNext ? QStringLiteral("Playing next") : QStringLiteral("Added to queue"));
    };
    if (!str(item, "videoId").isEmpty()) {
        add({str(item, "videoId")});
        return;
    }
    QVariantMap target = item.value(QStringLiteral("play")).toMap();
    if (target.isEmpty())
        target = {{QStringLiteral("playlistId"), bare(str(item, "browseId"))}};
    m_api->read(QStringLiteral("next"), target, this, [=, this](const QVariantMap &page, const QString &) {
        QJsonArray ids;
        for (const QVariant &entry : page.value(QStringLiteral("items")).toList()) {
            if (ids.size() < kMaxEnqueue)
                ids.append(str(entry.toMap(), "videoId"));
        }
        if (!ids.isEmpty())
            add(ids);
        else
            emit notice(QStringLiteral("Couldn't add to the queue"));
    });
}

// MARK: Last session

void Player::resumeLast()
{
    const QVariantMap last = m_settings.value(QStringLiteral("player/last")).toMap();
    if (!m_settings.value(QStringLiteral("app/resumeOnStart"), true).toBool() || str(last, "videoId").isEmpty() || hasSong())
        return;
    m_song = last;
    m_targetVideo = str(last, "videoId");
    m_targetList = m_songList = str(last, "playlistId");
    m_elapsed = m_resumeAt = std::max(0.0, last.value(QStringLiteral("position")).toDouble());
    m_holdPause = true;
    emit songChanged();
    emit positionChanged();
    emit stateChanged();
    fetchDetails();
}

void Player::savePosition()
{
    // The page starts every load at 0 before the seek lands; saving that would lose the position.
    if (m_song.isEmpty() || m_ad || m_resumeAt >= 0)
        return;
    m_savedPosition = m_elapsed;
    m_settings.setValue(QStringLiteral("player/last"), QVariantMap{
        {QStringLiteral("videoId"), videoId()}, {QStringLiteral("playlistId"), m_songList}, {QStringLiteral("position"), m_elapsed},
        {QStringLiteral("title"), m_song.value(QStringLiteral("title"))}, {QStringLiteral("artist"), m_song.value(QStringLiteral("artist"))},
        {QStringLiteral("artwork"), m_song.value(QStringLiteral("artwork"))}, {QStringLiteral("duration"), m_song.value(QStringLiteral("duration"))}});
}

// MARK: Events from the page

void Player::postMessage(const QString &document, const QString &text)
{
    if (!m_page || document == m_staleDocument || text.size() > 512 * 1024)
        return;
    m_document = document;
    const QJsonObject message = QJsonDocument::fromJson(text.toUtf8()).object();
    const QString type = message.value(QLatin1String("type")).toString();
    const double time = message.value(QLatin1String("time")).toDouble(-1);

    if (type == QLatin1String("ready")) {
        m_ready = true;
        m_syncShuffle = true;
        m_pageRepeat.clear();
        m_repeatTries = 0;
        run(QStringLiteral("setVolume"), {std::round(m_volume * 100)});
        run(m_muted ? QStringLiteral("mute") : QStringLiteral("unmute"));
        if (m_holdPause)
            run(QStringLiteral("pause"));
        emit stateChanged();
    } else if (type == QLatin1String("song")) {
        handleSong(message);
    } else if (type == QLatin1String("playback")) {
        const bool paused = message.value(QLatin1String("paused")).toBool();
        // The hold ends only with the user's own command: the page also reports "paused" before it starts by itself.
        if (!paused && m_holdPause)
            run(QStringLiteral("pause"));
        if (!paused && !m_holdPause) {
            m_playCheck.stop();
            m_wantsPlay = false;
            if (!m_ad && m_pending.isEmpty())
                m_starting = false;
        }
        const bool changed = paused != m_paused;
        m_paused = paused;
        if (time >= 0 && m_resumeAt < 0 && !m_ad)
            m_elapsed = time;
        if (changed && paused)
            savePosition();
        emit stateChanged();
        emit positionChanged();
        emit seeked();
    } else if (type == QLatin1String("time")) {
        // A pause sent before the page's player is fully up may be lost; time moving on shows that it was.
        if (m_holdPause && !m_paused)
            run(QStringLiteral("pause"));
        if (time < 0 || m_resumeAt >= 0 || m_ad)
            return;
        m_elapsed = time;
        if (m_starting && !m_paused && !m_ad && m_pending.isEmpty())
            setStarting(false);
        if (std::abs(time - m_savedPosition) >= 5)
            savePosition();
        if (m_attempts > 0 && m_playedFor.isValid() && m_playedFor.elapsed() > kStablePlayback)
            m_attempts = 0;
        emit positionChanged();
    } else if (type == QLatin1String("volume")) {
        // Every page load starts with the site's own volume, so the app's setting wins.
        const double level = message.value(QLatin1String("volume")).toDouble() / 100;
        if (message.value(QLatin1String("muted")).toBool() != m_muted)
            run(m_muted ? QStringLiteral("mute") : QStringLiteral("unmute"));
        else if (std::abs(level - m_volume) > 0.011 && !m_muted)
            run(QStringLiteral("setVolume"), {std::round(m_volume * 100)});
    } else if (type == QLatin1String("like")) {
        const QString status = message.value(QLatin1String("status")).toString();
        const QString id = message.value(QLatin1String("videoId")).toString();
        // Guests always read INDIFFERENT; the signed-in rating comes with the track details.
        if (id == videoId() && !m_session->isSignedIn())
            setLike(status);
    } else if (type == QLatin1String("repeat")) {
        m_pageRepeat = message.value(QLatin1String("repeatMode")).toString();
        m_repeatSync.start(kRepeatSettle);
    } else if (type == QLatin1String("shuffle")) {
        m_shuffled = message.value(QLatin1String("shuffle")).toBool();
        if (m_syncShuffle) {
            m_syncShuffle = false;
            if (!m_shuffled && (m_shuffleOnce || m_settings.value(QStringLiteral("player/shuffle"), false).toBool()))
                run(QStringLiteral("toggleShuffle"));
            m_shuffleOnce = false;
        }
        emit modesChanged();
    } else if (type == QLatin1String("queue")) {
        const QVariantList rows = message.value(QLatin1String("items")).toArray().toVariantList();
        if (rows.isEmpty() && isQueueLoading())
            return; // the page is only starting; the row of the picked song stays
        m_queue = rows;
        m_queueOffset = std::clamp(message.value(QLatin1String("offset")).toInt(), 0, 100000);
        // At first the page may have the picked song alone, and the rest a moment later, if there is any.
        if (m_queue.size() > 1) {
            m_queueWait.stop();
            m_pickFailed = false;
        } else if (m_queueWait.isActive()) {
            m_queueWait.start(kQueueSettle);
        }
        emit queueChanged();
        loadLikes();
    } else if (type == QLatin1String("ad")) {
        m_ad = message.value(QLatin1String("ad")).toBool();
        // No song is reported during an ad, and an ad may be longer than the wait for a load.
        if (m_ad && m_watchdog.isActive()) {
            m_watchdog.stop();
            m_adHeld = true;
        } else if (!m_ad && m_adHeld) {
            m_adHeld = false;
            if (!m_pending.isEmpty() || m_resumeAt >= 0)
                m_watchdog.start(kLoadTimeout);
        }
        emit stateChanged();
    } else if (type == QLatin1String("buffering")) {
        m_buffering = message.value(QLatin1String("buffering")).toBool();
        emit stateChanged();
    } else if (type == QLatin1String("error")) {
        const bool wasWanted = m_wantsPlay || !m_holdPause;
        m_watchdog.stop();
        m_wantsPlay = m_holdPause = false;
        m_resumeAt = -1;
        m_whenUp.clear();
        m_restoreQueue.clear();
        m_pending.clear();
        setStarting(false);
        emit songChanged();
        emit detailsChanged();
        emit notice(QStringLiteral("This track is unavailable"));
        if (isQueueLoading()) {
            m_pickFailed = true;
            m_queueWait.start(kQueueSettle);
        }
        // Skip on, unless the whole queue is unavailable.
        if ((++m_unavailable < m_queue.size() || isQueueLoading()) && wasWanted)
            m_skip.start();
    }
}

void Player::handleSong(const QJsonObject &message)
{
    const QJsonValue details = message.value(QLatin1String("videoDetails"));
    const QString id = Parser::at(details, "videoId").toString();
    if (id.isEmpty())
        return;
    m_watchdog.stop();
    if (m_wantsPlay && m_paused && m_resumeAt < 0 && id == m_targetVideo)
        run(QStringLiteral("play"));
    if (id == videoId() && m_resumeAt < 0 && m_pending.isEmpty())
        return;

    QString artist = Parser::at(details, "author").toString();
    const QJsonValue microformat = Parser::at(message, "microformat.microformatDataRenderer");
    if (Parser::at(details, "musicVideoType").toString() == QLatin1String("MUSIC_VIDEO_TYPE_PODCAST_EPISODE")) {
        if (const QString owner = Parser::at(microformat, "pageOwnerDetails.name").toString(); !owner.isEmpty())
            artist = owner;
    }
    const QJsonArray covers = Parser::at(details, "thumbnail.thumbnails").toArray();
    const bool isNew = id != videoId();
    m_song = {{QStringLiteral("videoId"), id},
              {QStringLiteral("title"), Parser::cleanupTitle(Parser::at(details, "title").toString().left(1024))},
              {QStringLiteral("artist"), Parser::cleanupTitle(artist.left(1024))},
              {QStringLiteral("artwork"), covers.isEmpty() ? QString() : Parser::at(covers.last(), "url").toString()},
              {QStringLiteral("duration"), Parser::at(details, "lengthSeconds").toString().toDouble()}};
    m_pending.clear();
    m_pickFailed = false;
    m_unavailable = 0;
    m_playedFor.start();
    if (m_resumeAt >= 0) {
        const double at = m_resumeAt;
        m_resumeAt = -1;
        m_elapsed = id == m_targetVideo ? at : 0;
        if (m_elapsed > 0)
            run(QStringLiteral("seekTo"), {m_elapsed});
        const bool skips = std::any_of(m_whenUp.cbegin(), m_whenUp.cend(), [](const auto &entry) { return entry.first == QLatin1String("next"); });
        if (m_wantsPlay || skips) // only now, so nothing sounds from 0:00
            m_holdPause = false;
        if (m_wantsPlay && !skips)
            run(QStringLiteral("play"));
        if (!m_restoreQueue.isEmpty())
            run(QStringLiteral("append"), {QJsonArray::fromStringList(m_restoreQueue)});
        m_queueEdited = !m_restoreQueue.isEmpty();
        m_restoreQueue.clear();
    } else {
        m_elapsed = 0;
    }
    for (const auto &[action, args] : std::exchange(m_whenUp, {}))
        run(action, args);
    m_targetVideo = id;
    m_songList = m_targetList;
    if (!m_paused && !m_ad)
        m_starting = false;
    emit songChanged();
    emit stateChanged();
    emit positionChanged();
    savePosition();
    if (isNew) {
        const QString known = ratingOf(id);
        setLike(known.isEmpty() ? QStringLiteral("INDIFFERENT") : known);
        fetchDetails();
        emit trackStarted();
    } else if (m_details.isEmpty() && !m_detailsLoading) {
        fetchDetails();
    } else {
        emit detailsChanged(); // the same song was picked again
    }
}

void Player::fetchDetails()
{
    m_details.clear();
    m_detailsLoading = true;
    emit detailsChanged();
    const QString id = videoId();
    m_api->read(QStringLiteral("next"), {{QStringLiteral("videoId"), id}, {QStringLiteral("playlistId"), m_targetList}}, this,
                [this, id](const QVariantMap &page, const QString &error) {
                    if (id != videoId())
                        return;
                    m_detailsLoading = false;
                    if (!error.isEmpty()) {
                        emit detailsChanged();
                        return;
                    }
                    const QVariantList items = page.value(QStringLiteral("items")).toList();
                    m_details = page;
                    m_details.remove(QStringLiteral("items"));
                    m_details[QStringLiteral("videoId")] = id;
                    for (const QVariant &entry : items) {
                        const QVariantMap track = entry.toMap();
                        if (str(track, "videoId") == id) {
                            m_details[QStringLiteral("artists")] = track.value(QStringLiteral("artists"));
                            m_details[QStringLiteral("album")] = track.value(QStringLiteral("album"));
                            break;
                        }
                    }
                    if (str(page, "videoId") == id && learnRating(id, str(page, "rating")))
                        emit ratingsChanged();
                    if (const QString known = ratingOf(id); !known.isEmpty())
                        setLike(known);
                    if (!m_page && m_queue.isEmpty())
                        showQueue(items);
                    emit detailsChanged();
                });
}

// A pick replaces the queue at once: its own row, and the rest when the page has it. The rest cannot be asked for
// ahead, a mix is different every time.
void Player::expectQueue(const QString &videoId, const QString &playlistId, const QVariantMap &item)
{
    if (!isQueueLoading()) // not when a pick replaces another one under way
        m_queueBefore = {m_queue, m_queueOffset};
    // A row of the queue shown now, played while the page is away: the list stays, the mark moves.
    const auto isPicked = [&videoId](const QVariant &entry) { return str(entry.toMap(), "videoId") == videoId; };
    if (playlistId == m_targetList && std::any_of(m_queue.cbegin(), m_queue.cend(), isPicked)) {
        bool found = false;
        for (QVariant &entry : m_queue) {
            QVariantMap row = entry.toMap();
            row[QStringLiteral("selected")] = !found && isPicked(entry);
            found = found || isPicked(entry);
            entry = row;
        }
        emit queueChanged();
        return;
    }
    m_queue.clear();
    m_pickFailed = false;
    m_queueWait.start(kLoadTimeout);
    QVariantMap track = item;
    track[QStringLiteral("videoId")] = videoId;
    showQueue(str(item, "title").isEmpty() ? QVariantList() : QVariantList{track});
}

// Until the page is up, Up next shows what the server would queue.
void Player::showQueue(const QVariantList &items)
{
    const QString current = isQueueLoading() && !items.isEmpty() ? str(items.first().toMap(), "videoId") : videoId();
    bool found = false;
    for (const QVariant &entry : items) {
        const QVariantMap track = entry.toMap();
        const bool selected = !found && str(track, "videoId") == current;
        found = found || selected;
        m_queue.append(QVariantMap{{QStringLiteral("videoId"), str(track, "videoId")}, {QStringLiteral("title"), str(track, "title")},
                                   {QStringLiteral("artist"), firstArtist(track)},
                                   {QStringLiteral("artwork"), str(track, "thumb")}, {QStringLiteral("length"), str(track, "duration")},
                                   {QStringLiteral("selected"), selected}});
    }
    m_queueOffset = 0;
    emit queueChanged();
    loadLikes();
}
