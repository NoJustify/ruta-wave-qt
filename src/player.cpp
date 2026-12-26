#include "player.h"
#include "innertube.h"
#include "parser.h"
#include "session.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QUrlQuery>
#include <QWebChannel>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineScript>
#include <QWebEngineScriptCollection>
#include <algorithm>
#include <cmath>

Q_LOGGING_CATEGORY(lcPlayer, "rutawave.player")

namespace {
constexpr int kLoadTimeout = 20000;
constexpr int kMaxAttempts = 2;
constexpr int kStablePlayback = 30000;
constexpr int kMaxEnqueue = 50;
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
} // namespace

class PlayerPage : public QWebEnginePage {
public:
    PlayerPage(QWebEngineProfile *profile, Player *player)
        : QWebEnginePage(profile, player)
        , m_player(player)
    {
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
    });
    m_volume = std::clamp(m_settings.value(QStringLiteral("player/volume"), 1.0).toDouble(), 0.0, 1.0);
    m_muted = m_settings.value(QStringLiteral("player/muted"), false).toBool();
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
        if (!ok && m_watchdog.isActive())
            m_watchdog.start(5000);
    });
    connect(m_page, &QWebEnginePage::renderProcessTerminated, this, [this](QWebEnginePage::RenderProcessTerminationStatus status, int) {
        if (status != QWebEnginePage::NormalTerminationStatus)
            crashed();
    });
}

void Player::reset()
{
    ++m_requestId;
    m_watchdog.stop();
    m_skip.stop();
    if (m_page) {
        m_page->deleteLater();
        m_page = nullptr;
    }
    m_song.clear();
    m_pending.clear();
    m_details.clear();
    m_queue.clear();
    m_queueOffset = 0;
    m_elapsed = 0;
    m_paused = true;
    m_ready = m_ad = m_buffering = m_starting = false;
    m_like = QStringLiteral("INDIFFERENT");
    m_targetVideo.clear();
    m_targetList.clear();
    m_document.clear();
    m_resumeAt = -1;
    m_restoreQueue.clear();
    m_holdPause = m_wantsPlay = false;
    emit songChanged();
    emit detailsChanged();
    emit stateChanged();
    emit queueChanged();
    emit likeChanged();
}

void Player::load(const QString &videoId, const QString &playlistId, double resumeAt)
{
    m_targetVideo = videoId;
    m_targetList = playlistId;
    m_resumeAt = resumeAt;
    m_holdPause = resumeAt >= 0;
    m_wantsPlay = !m_holdPause;
    m_restoreQueue.clear();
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
    if (!m_targetList.isEmpty())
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
    m_ready = false;
    m_buffering = false;
    m_ad = false;
    m_watchdog.start(kLoadTimeout);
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

void Player::failStart(const QString &text)
{
    m_watchdog.stop();
    m_wantsPlay = false;
    m_pending.clear();
    m_paused = true;
    setStarting(false);
    emit songChanged();
    emit notice(text);
}

// The page is about to be replaced: remember what the user heard and would hear next.
void Player::snapshotForRestore()
{
    if (m_resumeAt >= 0)
        return;
    m_holdPause = m_paused;
    m_wantsPlay = !m_paused;
    m_resumeAt = m_elapsed;
    m_restoreQueue.clear();
    const int current = queueIndex();
    for (int i = current + 1; current >= 0 && i < m_queue.size() && m_restoreQueue.size() < kMaxEnqueue; ++i)
        m_restoreQueue.append(str(m_queue.at(i).toMap(), "videoId"));
    // The tail is re-added by hand, so reloading the playlist as well would put its tracks first.
    if (!m_restoreQueue.isEmpty())
        m_targetList.clear();
}

void Player::crashed()
{
    qCWarning(lcPlayer) << "web process terminated";
    snapshotForRestore();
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

void Player::play()
{
    if (m_targetVideo.isEmpty())
        return;
    m_skip.stop();
    if (!m_ready || m_resumeAt >= 0) {
        // The page is not up yet, or has not sought to the saved position.
        m_wantsPlay = true;
        m_holdPause = false;
        setStarting(true);
        if (!m_watchdog.isActive()) {
            m_attempts = 0;
            reload();
        }
        return;
    }
    m_holdPause = false;
    run(QStringLiteral("play"));
}

void Player::pause()
{
    ++m_requestId; // a pick still being resolved must not sound later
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
    m_holdPause = false;
    if (!m_ad)
        command(QStringLiteral("next"));
}

void Player::previous()
{
    m_holdPause = false;
    command(QStringLiteral("previous"));
}

void Player::seek(double seconds)
{
    if (m_ad || !std::isfinite(seconds) || !command(QStringLiteral("seekTo"), {std::max(0.0, seconds)}))
        return;
    m_elapsed = std::max(0.0, seconds);
    emit positionChanged();
    emit seeked();
}

void Player::seekBy(double delta) { seek(std::min(m_elapsed + delta, duration())); }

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

void Player::cycleRepeat()
{
    if (!command(QStringLiteral("cycleRepeat")))
        return;
    m_settings.setValue(QStringLiteral("player/repeat"),
                        m_repeat == QLatin1String("NONE") ? QStringLiteral("ALL") : m_repeat == QLatin1String("ALL") ? QStringLiteral("ONE") : QStringLiteral("NONE"));
}

void Player::toggleShuffle()
{
    if (command(QStringLiteral("toggleShuffle")))
        m_settings.setValue(QStringLiteral("player/shuffle"), !m_shuffled);
}

void Player::rate(const QString &status)
{
    if (videoId().isEmpty())
        return;
    if (!m_session->isSignedIn()) {
        emit notice(QStringLiteral("Sign in to like songs"));
        return;
    }
    const QString previous = m_like;
    const QString rated = videoId();
    m_like = status;
    emit likeChanged();
    m_api->write(status == QLatin1String("LIKE") ? QStringLiteral("like/like") : status == QLatin1String("DISLIKE") ? QStringLiteral("like/dislike") : QStringLiteral("like/removelike"),
                 {{QStringLiteral("target"), QJsonObject{{QStringLiteral("videoId"), rated}}}}, this, [=, this](const QVariantMap &, const QString &error) {
                     if (error.isEmpty())
                         return;
                     if (videoId() == rated) {
                         m_like = previous;
                         emit likeChanged();
                     }
                     emit notice(QStringLiteral("Couldn't update the rating"));
                 });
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
    m_holdPause = false;
    if (const QJsonArray args = row(index); !args.isEmpty())
        command(QStringLiteral("jump"), args);
}

void Player::removeFromQueue(int index)
{
    if (const QJsonArray args = row(index); !args.isEmpty() && index != queueIndex())
        command(QStringLiteral("remove"), args);
}

void Player::moveInQueue(int from, int to)
{
    QJsonArray args = row(from);
    if (args.isEmpty() || from == to || to < 0 || to >= m_queue.size())
        return;
    args.append(m_queueOffset + to);
    command(QStringLiteral("move"), args);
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
        m_pending = {{QStringLiteral("title"), item.value(QStringLiteral("title"))}, {QStringLiteral("artist"), item.value(QStringLiteral("subtitle"))},
                     {QStringLiteral("artwork"), item.value(QStringLiteral("thumb"))}};
    }
    emit songChanged();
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
        const int id = ++m_requestId;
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

void Player::playTarget(const QVariantMap &target, const QVariantMap &preview, bool shuffle)
{
    const int id = ++m_requestId;
    const QString videoId = str(target, "videoId");
    const QString list = str(target, "playlistId");
    if (videoId.isEmpty() && list.isEmpty()) {
        emit notice(QStringLiteral("Couldn't play this"));
        return;
    }
    setPending(preview);
    m_shuffleOnce = shuffle;
    if (!videoId.isEmpty()) {
        load(videoId, list);
        return;
    }
    // A playlist-only target has no first track yet; one `next` request finds it.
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
        load(str(items.first().toMap(), "videoId"), list);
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
        const int id = ++m_requestId;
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
    if (!m_ready || m_queue.isEmpty()) {
        if (m_song.isEmpty())
            playItem(item); // nothing to add to: start with it
        else
            emit notice(QStringLiteral("Couldn't add to the queue"));
        return;
    }
    const QString done = playNext ? QStringLiteral("Playing next") : QStringLiteral("Added to queue");
    if (!str(item, "videoId").isEmpty()) {
        run(QStringLiteral("enqueue"), {QJsonArray{str(item, "videoId")}, playNext});
        emit notice(done);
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
        if (!ids.isEmpty() && command(QStringLiteral("enqueue"), {ids, playNext}))
            emit notice(done);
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
    setPending({{QStringLiteral("title"), last.value(QStringLiteral("title"))}, {QStringLiteral("subtitle"), last.value(QStringLiteral("artist"))},
                {QStringLiteral("thumb"), last.value(QStringLiteral("artwork"))}});
    load(str(last, "videoId"), str(last, "playlistId"), std::max(0.0, last.value(QStringLiteral("position")).toDouble()));
}

void Player::savePosition()
{
    // The page starts every load at 0 before the seek lands; saving that would lose the position.
    if (m_song.isEmpty() || m_ad || m_resumeAt >= 0)
        return;
    m_savedPosition = m_elapsed;
    m_settings.setValue(QStringLiteral("player/last"), QVariantMap{
        {QStringLiteral("videoId"), videoId()}, {QStringLiteral("playlistId"), m_targetList}, {QStringLiteral("position"), m_elapsed},
        {QStringLiteral("title"), m_song.value(QStringLiteral("title"))}, {QStringLiteral("artist"), m_song.value(QStringLiteral("artist"))},
        {QStringLiteral("artwork"), m_song.value(QStringLiteral("artwork"))}});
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
        m_syncRepeat = m_syncShuffle = true;
        run(QStringLiteral("setVolume"), {std::round(m_volume * 100)});
        run(m_muted ? QStringLiteral("mute") : QStringLiteral("unmute"));
        if (m_holdPause)
            run(QStringLiteral("pause"));
        emit stateChanged();
    } else if (type == QLatin1String("song")) {
        handleSong(message);
    } else if (type == QLatin1String("playback")) {
        const bool paused = message.value(QLatin1String("paused")).toBool();
        if (!paused && m_holdPause) {
            run(QStringLiteral("pause"));
        } else if (paused && m_holdPause && m_resumeAt < 0) {
            m_holdPause = false; // up, sought and paused: from here on the user decides
        }
        if (!paused && !m_holdPause) {
            m_wantsPlay = false;
            if (!m_ad && m_pending.isEmpty())
                m_starting = false;
        }
        const bool changed = paused != m_paused;
        m_paused = paused;
        if (time >= 0 && m_resumeAt < 0)
            m_elapsed = time;
        if (changed && paused)
            savePosition();
        emit stateChanged();
        emit positionChanged();
        emit seeked();
    } else if (type == QLatin1String("time")) {
        if (time < 0 || m_resumeAt >= 0)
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
        if (id == videoId() && !m_session->isSignedIn() && status != m_like) {
            m_like = status;
            emit likeChanged();
        }
    } else if (type == QLatin1String("repeat")) {
        static const QStringList order{QStringLiteral("NONE"), QStringLiteral("ALL"), QStringLiteral("ONE")};
        m_repeat = message.value(QLatin1String("repeatMode")).toString();
        if (m_syncRepeat) {
            m_syncRepeat = false;
            const qsizetype wanted = order.indexOf(m_settings.value(QStringLiteral("player/repeat"), QStringLiteral("NONE")).toString());
            const qsizetype reported = order.indexOf(m_repeat);
            if (wanted >= 0 && reported >= 0) {
                for (qsizetype i = 0; i < (wanted - reported + 3) % 3; ++i)
                    run(QStringLiteral("cycleRepeat"));
            }
        }
        emit modesChanged();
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
        m_queue = message.value(QLatin1String("items")).toArray().toVariantList();
        m_queueOffset = std::clamp(message.value(QLatin1String("offset")).toInt(), 0, 100000);
        emit queueChanged();
    } else if (type == QLatin1String("ad")) {
        m_ad = message.value(QLatin1String("ad")).toBool();
        emit stateChanged();
    } else if (type == QLatin1String("buffering")) {
        m_buffering = message.value(QLatin1String("buffering")).toBool();
        emit stateChanged();
    } else if (type == QLatin1String("error")) {
        m_watchdog.stop();
        m_wantsPlay = false;
        m_pending.clear();
        setStarting(false);
        emit songChanged();
        emit notice(QStringLiteral("This track is unavailable"));
        // Skip on, unless the whole queue is unavailable.
        if (++m_unavailable < m_queue.size() && !m_holdPause)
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
    m_unavailable = 0;
    m_playedFor.start();
    if (m_resumeAt >= 0) {
        const double at = m_resumeAt;
        m_resumeAt = -1;
        if (id == m_targetVideo && at > 0) {
            run(QStringLiteral("seekTo"), {at});
            m_elapsed = at;
        }
        if (m_wantsPlay) // only now, so nothing sounds from 0:00
            run(QStringLiteral("play"));
        if (!m_restoreQueue.isEmpty())
            run(QStringLiteral("append"), {QJsonArray::fromStringList(m_restoreQueue)});
        m_restoreQueue.clear();
    } else {
        m_elapsed = 0;
    }
    m_targetVideo = id;
    if (!m_paused && !m_ad)
        m_starting = false;
    emit songChanged();
    emit stateChanged();
    emit positionChanged();
    savePosition();
    if (isNew) {
        m_like = QStringLiteral("INDIFFERENT");
        emit likeChanged();
        fetchDetails();
        emit trackStarted();
    }
}

void Player::fetchDetails()
{
    m_details.clear();
    emit detailsChanged();
    const QString id = videoId();
    m_api->read(QStringLiteral("next"), {{QStringLiteral("videoId"), id}, {QStringLiteral("playlistId"), m_targetList}}, this,
                [this, id](const QVariantMap &page, const QString &error) {
                    if (!error.isEmpty() || id != videoId())
                        return;
                    m_details = page;
                    m_details.remove(QStringLiteral("items"));
                    for (const QVariant &entry : page.value(QStringLiteral("items")).toList()) {
                        const QVariantMap track = entry.toMap();
                        if (str(track, "videoId") == id) {
                            m_details[QStringLiteral("track")] = track;
                            break;
                        }
                    }
                    if (const QString rating = str(page, "rating"); !rating.isEmpty() && str(page, "videoId") == id && rating != m_like) {
                        m_like = rating;
                        emit likeChanged();
                    }
                    emit detailsChanged();
                });
}
